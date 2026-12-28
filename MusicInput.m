#import <Foundation/Foundation.h>
#import <CoreAudio/AudioHardware.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#include <stdatomic.h>
#include "MusicMode.h"

// The private aggregate has only the playback tap. It has no microphone or
// hardware output and never becomes the user's selected audio device.
struct MusicInput {
    MusicMeter *meter;
    atomic_int status,closing;
    AudioObjectID tap,aggregate,output;
    AudioDeviceIOProcID proc;
    unsigned rate;
    double checkIn;
};
static dispatch_queue_t audioQueue(void){
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once,^{queue=dispatch_queue_create("local.prism.SeaWindow.audio",DISPATCH_QUEUE_SERIAL);});
    return queue;
}
static OSStatus receiveAudio(AudioObjectID device,const AudioTimeStamp *now,
                             const AudioBufferList *in,const AudioTimeStamp *inputTime,
                             AudioBufferList *out,const AudioTimeStamp *outputTime,void *context){
    MusicInput *s=context;
    if(!in||!in->mNumberBuffers||atomic_load_explicit(&s->closing,memory_order_relaxed))return noErr;
    const AudioBuffer *a=&in->mBuffers[0];
    const float *l=a->mData;
    if(!l||!a->mNumberChannels)return noErr;
    unsigned n=a->mDataByteSize/sizeof(float)/a->mNumberChannels;
    if(a->mNumberChannels>=2){
        meterFeed(s->meter,l,l+1,a->mNumberChannels,n,s->rate);
    }else if(in->mNumberBuffers>=2 && in->mBuffers[1].mData && in->mBuffers[1].mNumberChannels==1){
        const AudioBuffer *b=&in->mBuffers[1];
        unsigned right=b->mDataByteSize/sizeof(float);
        meterFeed(s->meter,l,b->mData,1,n<right?n:right,s->rate);
    }else meterFeed(s->meter,l,l,1,n,s->rate);
    return noErr;
}
static BOOL readProperty(AudioObjectID id,AudioObjectPropertySelector selector,
                         AudioObjectPropertyScope scope,UInt32 size,void *data){
    AudioObjectPropertyAddress key={selector,scope,kAudioObjectPropertyElementMain};
    UInt32 bytes=size;
    return AudioObjectGetPropertyData(id,&key,0,NULL,&bytes,data)==noErr && bytes==size;
}
static AudioObjectID currentOutput(void){
    AudioObjectID output=kAudioObjectUnknown;
    readProperty(kAudioObjectSystemObject,kAudioHardwarePropertyDefaultOutputDevice,
                 kAudioObjectPropertyScopeGlobal,sizeof(output),&output);
    return output;
}
static void disconnectAudio(MusicInput *s){
    if(s->proc){
        AudioDeviceStop(s->aggregate,s->proc);
        AudioDeviceDestroyIOProcID(s->aggregate,s->proc);s->proc=NULL;
    }
    if(s->aggregate){AudioHardwareDestroyAggregateDevice(s->aggregate);s->aggregate=0;}
    if(@available(macOS 14.2,*)){
        if(s->tap){AudioHardwareDestroyProcessTap(s->tap);s->tap=0;}
    }
}
static BOOL connectAudio(MusicInput *s) API_AVAILABLE(macos(14.2)){
    s->output=currentOutput();
    if(!s->output)return NO;
    CATapDescription *desc=[[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:@[]];
    desc.name=@"海窗 · 音乐模式";desc.privateTap=YES;desc.muteBehavior=CATapUnmuted;
    if(AudioHardwareCreateProcessTap(desc,&s->tap)!=noErr || !s->tap)return NO;
    if(atomic_load(&s->closing))return NO;
    NSDictionary *config=@{
        @kAudioAggregateDeviceUIDKey:NSUUID.UUID.UUIDString,
        @kAudioAggregateDeviceNameKey:desc.name,
        @kAudioAggregateDeviceIsPrivateKey:@YES,
        @kAudioAggregateDeviceTapAutoStartKey:@NO,
        @kAudioAggregateDeviceTapListKey:@[@{@kAudioSubTapUIDKey:desc.UUID.UUIDString,
                                            @kAudioSubTapDriftCompensationKey:@YES}]
    };
    if(AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)config,&s->aggregate)!=noErr ||
       !s->aggregate)return NO;
    AudioStreamBasicDescription fmt={0};
    if(!readProperty(s->aggregate,kAudioDevicePropertyStreamFormat,kAudioObjectPropertyScopeInput,
                     sizeof(fmt),&fmt) &&
       !readProperty(s->tap,kAudioTapPropertyFormat,kAudioObjectPropertyScopeGlobal,sizeof(fmt),&fmt))return NO;
    if(fmt.mFormatID!=kAudioFormatLinearPCM || !(fmt.mFormatFlags&kAudioFormatFlagIsFloat) ||
       fmt.mBitsPerChannel!=32 || fmt.mSampleRate<8000 || fmt.mSampleRate>768000)return NO;
    s->rate=(unsigned)(fmt.mSampleRate+.5);
    if(atomic_load(&s->closing) ||
       AudioDeviceCreateIOProcID(s->aggregate,receiveAudio,s,&s->proc)!=noErr || !s->proc)return NO;
    return AudioDeviceStart(s->aggregate,s->proc)==noErr;
}
// Serialize all HAL work, including any first-use system prompt, away from
// AppKit. A route change (headphones, AirPlay) gets a new private tap.
static void connectSource(MusicInput *s){
    if(atomic_load(&s->closing))return;
    if(@available(macOS 14.2,*)){
        atomic_store(&s->status,INPUT_STARTING);
        disconnectAudio(s);
        if(connectAudio(s))atomic_store(&s->status,INPUT_READY);
        else{disconnectAudio(s);atomic_store(&s->status,INPUT_UNAVAILABLE);}
    }else atomic_store(&s->status,INPUT_UNSUPPORTED);
}
MusicInput *playbackOpen(void){
    MusicInput *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
    s->meter=meterCreate();
    if(!s->meter){free(s);return NULL;}
    atomic_init(&s->status,INPUT_STARTING);atomic_init(&s->closing,0);
    dispatch_async(audioQueue(),^{@autoreleasepool{connectSource(s);}});
    return s;
}
MusicStatus playbackRead(MusicInput *s,double dt,MusicFrame *out){
    MusicStatus status=atomic_load(&s->status);
    meterRead(s->meter,dt,out);
    if(status==INPUT_READY && (s->checkIn-=dt)<=0){
        s->checkIn=1.5;
        dispatch_async(audioQueue(),^{@autoreleasepool{
            if(atomic_load(&s->closing) || atomic_load(&s->status)!=INPUT_READY)return;
            AudioObjectID output=currentOutput();
            Float64 rate=0;
            UInt32 alive=0;
            // A lost route can return with exactly the same device ID.
            // Let the shared controller handle failures, including a missing
            // default device, while valid route changes get an immediate tap.
            if(output && output!=s->output)connectSource(s);
            else if(!output ||
                    (readProperty(s->aggregate,kAudioDevicePropertyDeviceIsAlive,kAudioObjectPropertyScopeGlobal,
                                  sizeof(alive),&alive) && !alive) ||
                    !readProperty(s->aggregate,kAudioDevicePropertyNominalSampleRate,kAudioObjectPropertyScopeGlobal,
                                  sizeof(rate),&rate))
                atomic_store(&s->status,INPUT_UNAVAILABLE);
            else if((unsigned)(rate+.5)!=s->rate)connectSource(s);
        }});
    }
    return status;
}
void playbackClose(MusicInput *s){
    atomic_store(&s->closing,1);
    dispatch_async(audioQueue(),^{
        disconnectAudio(s);meterDestroy(s->meter);free(s);
    });
}

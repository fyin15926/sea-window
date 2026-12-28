#define _WIN32_WINNT 0x0a00
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <mmreg.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "../MusicMode.h"

// Use the shared playback endpoint in loopback mode. All COM objects live
// and die in this worker's MTA. No capture endpoint or microphone is opened.
struct MusicInput {
    MusicMeter *meter;
    HANDLE done;
    atomic_int status;
};
static int encoding(const WAVEFORMATEX *fmt){
    int kind=fmt->wFormatTag;
    if(kind==WAVE_FORMAT_EXTENSIBLE){
        if(fmt->cbSize<sizeof(WAVEFORMATEXTENSIBLE)-sizeof(*fmt))return 0;
        const GUID *id=&((const WAVEFORMATEXTENSIBLE *)fmt)->SubFormat;
        GUID sub={id->Data1,0,0x10,{0x80,0,0,0xaa,0,0x38,0x9b,0x71}};
        if(!IsEqualGUID(id,&sub))return 0;
        kind=id->Data1;
    }
    int bits=fmt->wBitsPerSample;
    if(fmt->nChannels<1||fmt->nChannels>32||fmt->nBlockAlign!=fmt->nChannels*(bits/8)||
       fmt->nSamplesPerSec<8000||fmt->nSamplesPerSec>768000)return 0;
    if(kind==WAVE_FORMAT_IEEE_FLOAT && bits==32)return kind;
    return kind==WAVE_FORMAT_PCM && (bits==16||bits==24||bits==32)?kind:0;
}
static float readSample(const BYTE *p,int kind,int bytes){
    if(kind==WAVE_FORMAT_IEEE_FLOAT){float f;memcpy(&f,p,4);return f;}
    uint32_t value=0;
    for(int i=0;i<bytes;i++)value|=(uint32_t)p[i]<<(i*8);
    return (int32_t)(value<<(32-8*bytes))*(1.f/2147483648.f);
}
static void decode(MusicMeter *meter,const WAVEFORMATEX *fmt,int kind,
                   const BYTE *data,UINT32 n,DWORD flags){
    unsigned channels=fmt->nChannels,bytes=fmt->wBitsPerSample/8;
    if(flags&AUDCLNT_BUFFERFLAGS_SILENT)data=NULL;
    if(data && kind==WAVE_FORMAT_IEEE_FLOAT && channels<=2){
        const float *left=(const float *)data;
        meterFeed(meter,left,left+(channels-1),channels,n,fmt->nSamplesPerSec);
        return;
    }
    float block[512][2];
    DWORD layout=fmt->wFormatTag==WAVE_FORMAT_EXTENSIBLE?
                 ((const WAVEFORMATEXTENSIBLE *)fmt)->dwChannelMask:0;
    while(n){
        unsigned count=n>512?512:n;
        for(unsigned j=0;j<count;j++){
            float l=0,r=0;
            if(data){
                DWORD speakers=layout;
                for(unsigned c=0;c<channels;c++){
                    float v=readSample(data+c*bytes,kind,bytes);
                    DWORD channel=speakers?speakers&(~speakers+1):1u<<c;
                    speakers&=speakers-1;
                    // Front, center/LFE and surround channels in speaker-mask order.
                    if(channels==1){l=r=v;}
                    else if(channel==1)l+=v;
                    else if(channel==2)r+=v;
                    else if(channel&(16|64|512|4096|32768))l+=v*.7f;
                    else if(channel&(32|128|1024|16384|131072))r+=v*.7f;
                    else{l+=v*.6f;r+=v*.6f;}
                }
                data+=fmt->nBlockAlign;
            }
            block[j][0]=l;block[j][1]=r;
        }
        meterFeed(meter,&block[0][0],&block[0][1],2,count,fmt->nSamplesPerSec);
        n-=count;
    }
}
static BOOL sameOutput(IMMDeviceEnumerator *devices,const WCHAR *expected){
    IMMDevice *current=NULL;
    WCHAR *id=NULL;
    BOOL same=SUCCEEDED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices,eRender,eConsole,&current)) &&
              SUCCEEDED(IMMDevice_GetId(current,&id)) && !wcscmp(id,expected);
    if(current)IMMDevice_Release(current);
    CoTaskMemFree(id);
    return same;
}
static void listenToPlayback(MusicInput *s,IMMDeviceEnumerator *devices){
    IMMDevice *endpoint=NULL;
    IAudioClient *client=NULL;
    IAudioCaptureClient *stream=NULL;
    WAVEFORMATEX *fmt=NULL;
    WCHAR *id=NULL;
    int kind;
    if(FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices,eRender,eConsole,&endpoint)) ||
       FAILED(IMMDevice_GetId(endpoint,&id)) ||
       FAILED(IMMDevice_Activate(endpoint,&IID_IAudioClient,CLSCTX_ALL,NULL,(void **)&client)) ||
       FAILED(IAudioClient_GetMixFormat(client,&fmt)) || !(kind=encoding(fmt)) ||
       FAILED(IAudioClient_Initialize(client,AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,
                                      1000000,0,fmt,NULL)) ||
       FAILED(IAudioClient_GetService(client,&IID_IAudioCaptureClient,(void **)&stream)) ||
       WaitForSingleObject(s->done,0)!=WAIT_TIMEOUT || FAILED(IAudioClient_Start(client)))goto cleanup;
    atomic_store(&s->status,INPUT_READY);
    ULONGLONG next=GetTickCount64()+1250;
    while(WaitForSingleObject(s->done,12)==WAIT_TIMEOUT){
        if(GetTickCount64()>=next){
            if(!sameOutput(devices,id))break;
            next=GetTickCount64()+1250;
        }
        for(;;){
            UINT32 n=0;
            DWORD flags=0;
            BYTE *data=NULL;
            if(FAILED(IAudioCaptureClient_GetNextPacketSize(stream,&n)))goto stop;
            if(!n)break;
            HRESULT hr=IAudioCaptureClient_GetBuffer(stream,&data,&n,&flags,NULL,NULL);
            if(hr==AUDCLNT_S_BUFFER_EMPTY)break;
            if(FAILED(hr))goto stop;
            decode(s->meter,fmt,kind,data,n,flags);
            if(FAILED(IAudioCaptureClient_ReleaseBuffer(stream,n)))goto stop;
        }
    }
stop:
    IAudioClient_Stop(client);
cleanup:
    if(stream)IAudioCaptureClient_Release(stream);
    if(client)IAudioClient_Release(client);
    if(endpoint)IMMDevice_Release(endpoint);
    CoTaskMemFree(fmt);CoTaskMemFree(id);
}
static DWORD WINAPI playbackWorker(void *context){
    MusicInput *s=context;
    HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    IMMDeviceEnumerator *devices=NULL;
    if(SUCCEEDED(hr) && SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,
                                    &IID_IMMDeviceEnumerator,(void **)&devices))){
        listenToPlayback(s,devices);
        IMMDeviceEnumerator_Release(devices);
    }
    if(SUCCEEDED(hr))CoUninitialize();
    // The controller owns retry scheduling. Keep the meter alive until
    // playbackClose relinquishes it, including after a failed open.
    atomic_store(&s->status,INPUT_UNAVAILABLE);
    WaitForSingleObject(s->done,INFINITE);
    CloseHandle(s->done);meterDestroy(s->meter);free(s);
    return 0;
}
MusicInput *playbackOpen(void){
    MusicInput *s=calloc(1,sizeof(*s));
    if(!s)return NULL;
    atomic_init(&s->status,INPUT_STARTING);
    s->meter=meterCreate();
    s->done=CreateEventW(NULL,TRUE,FALSE,NULL);
    HANDLE thread=s->meter&&s->done?CreateThread(NULL,0,playbackWorker,s,0,NULL):NULL;
    if(!thread){
        if(s->done)CloseHandle(s->done);
        meterDestroy(s->meter);free(s);return NULL;
    }
    CloseHandle(thread);
    return s;
}
MusicStatus playbackRead(MusicInput *s,double dt,MusicFrame *out){
    meterRead(s->meter,dt,out);
    return atomic_load(&s->status);
}
void playbackClose(MusicInput *s){
    // Relinquish UI ownership immediately. The worker disposes of its own
    // meter after the endpoint is stopped, even during a slow device switch.
    SetEvent(s->done);
}

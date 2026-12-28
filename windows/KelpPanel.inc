// A modeless dialog keeps the animation and playback meter running during edits.
static const WCHAR *styleNames[]={L"海底音乐剧 · 全员起舞",L"双声潮汐 · 左右海草",
    L"鱼群领舞 · 鱼列起伏",L"海窗合奏 · 海草和鱼群",L"自然巡游 · 仅海草跟歌"};
static void refreshKelp(HWND panel){
    for(int i=0;i<4;i++){
        int v=fieldValue(kelpRange,i);
        WCHAR text[16];swprintf(text,16,L"%d%%",v);
        SetDlgItemTextW(panel,320+i,text);
        SendDlgItemMessageW(panel,310+i,TBM_SETPOS,TRUE,v);
    }
}
static void saveKelp(HWND panel,uint32_t value){
    kelpRange=value;
    if(!testing)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"KelpRange",REG_DWORD,&kelpRange,sizeof(kelpRange));
    sceneSetKelp(value);refreshKelp(panel);
    if(!hidden)draw();
}
static void kelpMode(HWND panel){
    for(int i=0;i<MUSIC_STYLES;i++)if(styleOrder[i]==musicStyle())
        SendDlgItemMessageW(panel,301,CB_SETCURSEL,i,0);
    SetDlgItemTextW(panel,302,musicMode()==MUSIC_OFF?L"无声试跳 15 秒，或开始跟随电脑播放的声音。":musicTitle());
    SetDlgItemTextW(panel,303,musicMode()==MUSIC_LIVE?L"停止跟歌":L"开始跟歌");
    SetDlgItemTextW(panel,304,musicMode()==MUSIC_DEMO?L"结束试跳":L"无声试跳");
    EnableWindow(GetDlgItem(panel,304),musicMode()!=MUSIC_LIVE);
}
static INT_PTR CALLBACK kelpDialog(HWND panel,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
        case WM_INITDIALOG:{
            kelpPanel=panel;
            for(int i=0;i<MUSIC_STYLES;i++)
                SendDlgItemMessageW(panel,301,CB_ADDSTRING,0,(LPARAM)styleNames[styleOrder[i]]);
            for(int i=0;i<4;i++)
                SendDlgItemMessageW(panel,310+i,TBM_SETRANGE,TRUE,MAKELONG(fieldMin(i),fieldMax(i)));
            refreshKelp(panel);kelpMode(panel);
            return TRUE;
        }
        case WM_HSCROLL:{
            int row=GetDlgCtrlID((HWND)l)-310;
            if(row<0 || row>=4)return FALSE;
            int v=(int)SendMessageW((HWND)l,TBM_GETPOS,0,0);
            saveKelp(panel,kelpEdit(kelpRange,row,v));return TRUE;
        }
        case WM_COMMAND:{
            int id=LOWORD(w);
            if(id==IDCANCEL){DestroyWindow(panel);return TRUE;}
            if(id>=330 && id<338){
                int i=(id-330)%4;
                saveKelp(panel,kelpEdit(kelpRange,i,fieldValue(kelpRange,i)+(id<334?-1:1)));
            }else if(id==305)saveKelp(panel,kelpDefaults());
            else if(id==303 || id==304)action(id==303?MUSIC:MUSIC_TEST);
            else if(id==301 && HIWORD(w)==CBN_SELCHANGE){
                int i=(int)SendDlgItemMessageW(panel,301,CB_GETCURSEL,0,0);
                if(i>=0 && i<MUSIC_STYLES)action(FX+styleOrder[i]);
            }else return FALSE;
            return TRUE;
        }
        case WM_CLOSE:DestroyWindow(panel);return TRUE;
        case WM_DESTROY:kelpPanel=NULL;return TRUE;
    }
    return FALSE;
}
static void showKelp(void){
    if(!kelpPanel){
        INITCOMMONCONTROLSEX init={sizeof(init),ICC_BAR_CLASSES};
        if(!InitCommonControlsEx(&init) ||
           !CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(106),NULL,kelpDialog,0))return;
    }
    if(!testing){ShowWindow(kelpPanel,SW_SHOW);SetForegroundWindow(kelpPanel);}
}

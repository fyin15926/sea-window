// Modeless, explicit opt-in. Pipe traffic stays separate from Win32 window
// messages. Only the child process reads network data or has session keys.
static HWND letters;
static HANDLE toPeer,fromPeer;
static BOOL paired;
static char lineBuf[1024];
static DWORD buffered;
enum { CODE_BOX=201,JOIN_PAIR,MAKE_CODE,COPY_CODE,APPROVE_PAIR,STOP_PAIR,
       PAIR_STATE,PAIR_NOTE,LETTER_BOX,TRY_LETTER,SEND_LETTER };
static void note(const WCHAR *s){SetDlgItemTextW(letters,PAIR_NOTE,s);}
static void enableLetter(int id,BOOL enabled){EnableWindow(GetDlgItem(letters,id),enabled);}
static void disconnectPeer(void){
    if(toPeer)CloseHandle(toPeer);
    if(fromPeer)CloseHandle(fromPeer);
    toPeer=fromPeer=NULL;
    if(tour.letter)endClock();
    buffered=0;paired=FALSE;
    KillTimer(letters,1);
    enableLetter(MAKE_CODE,TRUE);enableLetter(JOIN_PAIR,TRUE);
    enableLetter(COPY_CODE,FALSE);enableLetter(APPROVE_PAIR,FALSE);
    enableLetter(SEND_LETTER,FALSE);enableLetter(STOP_PAIR,FALSE);
    SendDlgItemMessageW(letters,CODE_BOX,EM_SETREADONLY,FALSE,0);
    SetDlgItemTextW(letters,CODE_BOX,L"");SetDlgItemTextW(letters,PAIR_STATE,L"未配对");
}
static void peerCommand(const WCHAR *op,const WCHAR *value){
    if(!toPeer)return;
    WCHAR cmd[96];char u8[384];DWORD sent;
    swprintf(cmd,ARRAYSIZE(cmd),L"%ls%ls%ls\n",op,value?L"\t":L"",value?value:L"");
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,cmd,-1,u8,sizeof(u8),NULL,NULL);
    if(!n||!WriteFile(toPeer,u8,n-1,&sent,NULL)||sent!=(DWORD)(n-1)){
        disconnectPeer();note(L"连接中断，请重试");
    }
}
static void startPeer(BOOL host){
    if(toPeer)return;
    WCHAR path[32768],code[64]={0};
    if(!host){
        GetDlgItemTextW(letters,CODE_BOX,code,ARRAYSIZE(code));
        if(!*code||wcspbrk(code,L"\r\n\t")){note(L"请粘贴有效配对码");return;}
    }
    DWORD len=GetModuleFileNameW(NULL,path,ARRAYSIZE(path));
    if(!len||len>ARRAYSIZE(path)-20||!wcsrchr(path,L'\\'))return;
    wcscpy(wcsrchr(path,L'\\')+1,L"SeaLink.exe");
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE in=NULL,out=NULL;
    STARTUPINFOW si={.cb=sizeof(si),.dwFlags=STARTF_USESTDHANDLES};
    PROCESS_INFORMATION pi={0};
    if(CreatePipe(&in,&toPeer,&sa,0)&&CreatePipe(&fromPeer,&out,&sa,0)&&
       SetHandleInformation(toPeer,HANDLE_FLAG_INHERIT,0)&&SetHandleInformation(fromPeer,HANDLE_FLAG_INHERIT,0)){
        si.hStdInput=in;si.hStdOutput=out;si.hStdError=out;
        CreateProcessW(path,NULL,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi);
    }
    if(in)CloseHandle(in);
    if(out)CloseHandle(out);
    if(!pi.hProcess){disconnectPeer();note(L"请将 SeaLink.exe 和 SeaWindow.exe 一起解压后运行");return;}
    CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
    enableLetter(MAKE_CODE,FALSE);enableLetter(JOIN_PAIR,FALSE);enableLetter(STOP_PAIR,TRUE);
    SendDlgItemMessageW(letters,CODE_BOX,EM_SETREADONLY,TRUE,0);
    SetDlgItemTextW(letters,PAIR_STATE,L"正在连接");note(L"");
    if(!SetTimer(letters,1,100,NULL)){disconnectPeer();return;}
    peerCommand(host?L"new":L"join",host?NULL:code);
}
static void readEvent(char *line){
    char *tab=strchr(line,'\t');if(!tab)return;
    *tab++=0;WCHAR value[256],str[320];
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,tab,-1,value,ARRAYSIZE(value)))return;
    if(!strcmp(line,"code")){
        SetDlgItemTextW(letters,CODE_BOX,value);enableLetter(COPY_CODE,TRUE);
        SetDlgItemTextW(letters,PAIR_STATE,L"等待朋友加入");note(L"点击「复制」，将配对码私发给朋友。");
    }else if(!strcmp(line,"verify")||!strcmp(line,"compare")){
        BOOL host=!strcmp(line,"verify");enableLetter(APPROVE_PAIR,host);
        SetDlgItemTextW(letters,CODE_BOX,L"");enableLetter(COPY_CODE,FALSE);
        swprintf(str,ARRAYSIZE(str),L"核对数字    %ls",value);SetDlgItemTextW(letters,PAIR_STATE,str);
        note(host?L"请通过其他渠道核对朋友看到的 6 位数字。不同请断开。":L"请告诉朋友这 6 位数字，等对方确认。不同请断开。");
    }else if(!strcmp(line,"ready")){
        paired=TRUE;enableLetter(SEND_LETTER,TRUE);
        SetDlgItemTextW(letters,PAIR_STATE,L"已配对");note(value);
    }else if(!strcmp(line,"letter")){
        BOOL ok=paired&&playLetter(value);
        peerCommand(ok?L"shown":L"busy",NULL);note(ok?L"正在播放朋友的来信":L"海窗正忙，本次来信未播放");
    }else if(!strcmp(line,"status"))note(value);
    else if(!strcmp(line,"end")){disconnectPeer();note(value);}
}
static void pollPeer(void){
    DWORD avail,n;char data[1024];
    if(!fromPeer)return;
    if(!PeekNamedPipe(fromPeer,NULL,0,NULL,&avail,NULL)){disconnectPeer();note(L"连接已断开");return;}
    if(!avail||!ReadFile(fromPeer,data,min(sizeof(data),avail),&n,NULL))return;
    for(DWORD i=0;i<n&&fromPeer;i++){
        if(data[i]=='\n'){lineBuf[buffered]=0;buffered=0;readEvent(lineBuf);}
        else if(buffered+1<sizeof(lineBuf))lineBuf[buffered++]=data[i];
        else{disconnectPeer();break;}
    }
}
static INT_PTR CALLBACK letterDialog(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        letters=h;disconnectPeer();
        SendDlgItemMessageW(h,CODE_BOX,EM_SETLIMITTEXT,48,0);
        SendDlgItemMessageW(h,LETTER_BOX,EM_SETLIMITTEXT,40,0);
        return TRUE;
    }
    if(msg==WM_TIMER){pollPeer();return TRUE;}
    if(msg==WM_CLOSE){DestroyWindow(h);return TRUE;}
    if(msg==WM_DESTROY){disconnectPeer();letters=NULL;return TRUE;}
    if(msg!=WM_COMMAND||HIWORD(wp)!=BN_CLICKED)return FALSE;
    int op=LOWORD(wp);
    switch(op){
        case IDCANCEL:DestroyWindow(h);break;
        case JOIN_PAIR:case MAKE_CODE:startPeer(op==MAKE_CODE);break;
        case STOP_PAIR:disconnectPeer();note(L"已断开，配对码失效。");break;
        case APPROVE_PAIR:enableLetter(APPROVE_PAIR,FALSE);peerCommand(L"approve",NULL);break;
        case COPY_CODE:
            SendDlgItemMessageW(h,CODE_BOX,EM_SETSEL,0,-1);
            SendDlgItemMessageW(h,CODE_BOX,WM_COPY,0,0);
            note(L"已复制，请私发给要配对的朋友。");break;
        case TRY_LETTER:case SEND_LETTER:{
            WCHAR text[64];LetterPages pages;
            GetDlgItemTextW(h,LETTER_BOX,text,ARRAYSIZE(text));
            WCHAR *s=text;
            while(*s==' ')s++;
            size_t len=wcslen(s);
            while(len&&s[len-1]==' ')s[--len]=0;
            if(!splitLetter(&pages,s,(int)len)){note(L"最多 12 个汉字或 24 个英文字符，暂不支持表情。");break;}
            if(op==TRY_LETTER)note(playLetter(s)?L"正在本机预览，未发送":L"请先显示并恢复海窗，等待当前动画结束。");
            else if(paired)peerCommand(L"send",s);
            break;
        }
        default:return FALSE;
    }
    return TRUE;
}
static void openLetters(void){
    if(!letters)letters=CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(105),NULL,letterDialog,0);
    if(letters){ShowWindow(letters,SW_RESTORE);SetForegroundWindow(letters);}
}

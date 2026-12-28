// This setting stays local and has no connection to the pairing dialog.
static WCHAR reminder[LETTER_MAX+1];
static HWND reminderWindow;
static void loadReminder(void){
    WCHAR saved[LETTER_MAX+1]={0};
    DWORD size=sizeof(saved);
    LetterPages pages;
    if(testing || RegGetValueW(HKEY_CURRENT_USER,key,L"ClockReminder",RRF_RT_REG_SZ,
                              NULL,saved,&size)!=ERROR_SUCCESS ||
       !clockMessage(&pages,reminder,saved,(int)wcslen(saved)))
        clockMessage(&pages,reminder,NULL,0);
}
static INT_PTR CALLBACK reminderDialog(HWND panel,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
    case WM_INITDIALOG:
        reminderWindow=panel;
        SendDlgItemMessageW(panel,401,EM_SETLIMITTEXT,128,0);
        SetDlgItemTextW(panel,401,reminder);
        SendDlgItemMessageW(panel,401,EM_SETSEL,0,-1);
        return TRUE;
    case WM_COMMAND:{
        int id=LOWORD(w);
        if(id==IDCANCEL){DestroyWindow(panel);return TRUE;}
        if(id!=IDOK && id!=403 && id!=404)return FALSE;
        LetterPages pages;WCHAR input[129],text[LETTER_MAX+1];
        if(id==404){
            clockMessage(&pages,text,NULL,0);
            SetDlgItemTextW(panel,401,text);
            SetDlgItemTextW(panel,402,L"点击保存，恢复默认提醒。");
            return TRUE;
        }
        int n=GetDlgItemTextW(panel,401,input,ARRAYSIZE(input));
        if(!clockMessage(&pages,text,input,n)){
            SetDlgItemTextW(panel,402,L"最多 12 个汉字或 24 个英文字符，暂不支持表情。");
            return TRUE;
        }
        if(!testing && RegSetKeyValueW(HKEY_CURRENT_USER,key,L"ClockReminder",REG_SZ,text,
                  (DWORD)((wcslen(text)+1)*sizeof(WCHAR)))!=ERROR_SUCCESS){
            SetDlgItemTextW(panel,402,L"保存失败，请检查本机设置权限。");return TRUE;
        }
        wcscpy(reminder,text);
        DestroyWindow(panel);
        if(id==403)action(PREVIEW);
        return TRUE;
    }
    case WM_CLOSE:DestroyWindow(panel);return TRUE;
    case WM_DESTROY:reminderWindow=NULL;return TRUE;
    }
    return FALSE;
}
static void editReminder(void){
    if(!reminderWindow && !CreateDialogParamW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(107),
                                              NULL,reminderDialog,0))return;
    if(!testing){ShowWindow(reminderWindow,SW_SHOW);SetForegroundWindow(reminderWindow);}
}

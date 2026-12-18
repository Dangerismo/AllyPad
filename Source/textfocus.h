// The only outgoing UI Automation result is a flag. Never query text, keystrokes,
// password values, window captions or clipboard data. Runs outside the input loop.
#include <oleauto.h>
#include <uiautomationclient.h>
static int propertyBool(IUIAutomationElement *e,PROPERTYID id){
    VARIANT v;VariantInit(&v);
    int val=-1;
    if(SUCCEEDED(IUIAutomationElement_GetCurrentPropertyValue(e,id,&v)) && V_VT(&v)==VT_BOOL)
        val=V_BOOL(&v)!=VARIANT_FALSE;
    VariantClear(&v);return val;
}
static bool inputField(IUIAutomation *ui) {
    HWND fg=GetForegroundWindow();DWORD pid=0;
    DWORD tid=fg?GetWindowThreadProcessId(fg,&pid):0;
    if(!tid||!pid||pid==GetCurrentProcessId())return false;
    GUITHREADINFO g={.cbSize=sizeof(g)};
    bool caret=GetGUIThreadInfo(tid,&g) && g.hwndCaret && g.hwndFocus==g.hwndCaret;
    if(caret && (GetWindowLongPtrW(g.hwndCaret,GWL_STYLE)&ES_READONLY)){
        wchar_t cls[48]={0};GetClassNameW(g.hwndCaret,cls,48);
        if(!_wcsicmp(cls,L"Edit") || !_wcsnicmp(cls,L"RichEdit",8))return false;
    }
    IUIAutomationElement *e=NULL;
    if(!ui || FAILED(IUIAutomation_GetFocusedElement(ui,&e)) || !e)return caret;
    CONTROLTYPEID kind=0;
    BOOL hasFocus=TRUE,enabled=TRUE;
    IUIAutomationElement_get_CurrentControlType(e,&kind);
    IUIAutomationElement_get_CurrentHasKeyboardFocus(e,&hasFocus);
    IUIAutomationElement_get_CurrentIsEnabled(e,&enabled);
    bool writable=false;
    if((hasFocus || caret) && enabled){
        int ro=propertyBool(e,UIA_ValueIsReadOnlyPropertyId);
        if(ro!=1){
            writable=caret || kind==UIA_EditControlTypeId ||
                (kind==UIA_ComboBoxControlTypeId && ro==0) ||
                propertyBool(e,UIA_IsPasswordPropertyId)==1;
            if(!writable && (kind==UIA_DocumentControlTypeId || kind==UIA_CustomControlTypeId ||
                kind==UIA_PaneControlTypeId || kind==UIA_TextControlTypeId)){
                writable=kind!=UIA_DocumentControlTypeId && propertyBool(e,UIA_IsTextEditPatternAvailablePropertyId)==1;
                if(!writable) {
                    const GUID patternId={0x506a921a,0xfcc9,0x409f,{0xb2,0x3b,0x37,0xeb,0x74,0x10,0x68,0x72}};
                    IUIAutomationTextPattern2 *pat=NULL;
                    if(SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(e,UIA_TextPattern2Id,&patternId,(void**)&pat)) && pat){
                        IUIAutomationTextRange *range=NULL;BOOL active=FALSE;
                        if(SUCCEEDED(IUIAutomationTextPattern2_GetCaretRange(pat,&active,&range)))writable=!!active;
                        if(range)IUIAutomationTextRange_Release(range);
                        IUIAutomationTextPattern2_Release(pat);
                    }
                }
            }
        }
    }
    IUIAutomationElement_Release(e);return writable && GetForegroundWindow()==fg;
}
static DWORD WINAPI focusLoop(void *unused) {
    (void)unused;
    HRESULT hr=CoInitializeEx(NULL,COINIT_MULTITHREADED);
    const GUID cls={0xff48dba4,0x60ef,0x4201,{0xaa,0x87,0x54,0x10,0x3e,0xef,0x59,0x4e}};
    const GUID iid={0x30cbe57d,0xd9d0,0x452a,{0xab,0x13,0x7a,0xc5,0xac,0x48,0x25,0xee}};
    IUIAutomation *ui=NULL;
    if(SUCCEEDED(hr))CoCreateInstance(&cls,NULL,CLSCTX_INPROC_SERVER,&iid,(void**)&ui);
    int misses=0;
    do{
        if(!wantFocus){misses=0;InterlockedExchange(&editFocus,0);}
        else if(inputField(ui) && wantFocus) {misses=0;InterlockedExchange(&editFocus,1);}
        else if(++misses>=3){misses=3;InterlockedExchange(&editFocus,0);}
    }while(WaitForSingleObject(quit,165)==WAIT_TIMEOUT);
    if(ui)IUIAutomation_Release(ui);
    if(SUCCEEDED(hr))CoUninitialize();
    return 0;
}

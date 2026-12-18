// DPAPI binds the remembered pairing to this Windows user. No startup hook.
#include <wincrypt.h>
#include <dpapi.h>
static const wchar_t *bondPath=L"Software\\AllyPad\\2";
static DWORD preference(const wchar_t *key,DWORD def){
    DWORD value=0,n=sizeof(value);
    if(RegGetValueW(HKEY_CURRENT_USER,bondPath,key,RRF_RT_REG_DWORD,NULL,&value,&n)!=ERROR_SUCCESS)return def;
    return value;
}
static void remember(const wchar_t *key,DWORD value){
    RegSetKeyValueW(HKEY_CURRENT_USER,bondPath,key,REG_DWORD,&value,sizeof(value));
}
static int profile;
static const wchar_t *bondValue(void){return HOST?L"Ally":profile?L"Laptop2":L"Laptop";}
static void readPair(void){
    BYTE buf[4096]; DWORD n=sizeof(buf);
    if(RegGetValueW(HKEY_CURRENT_USER,bondPath,bondValue(),RRF_RT_REG_BINARY,NULL,buf,&n)!=ERROR_SUCCESS) return;
    DATA_BLOB input={n,buf},output={0};
    if(CryptUnprotectData(&input,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&output)){
        if(output.cbData==sizeof(Partner))memcpy(&pair,output.pbData,sizeof(pair));
        SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);
        pair.name[31]=0; if(!paired()) SecureZeroMemory(&pair,sizeof(pair));
    }
}
static bool savePair(void){
    DATA_BLOB in={sizeof(pair),(BYTE*)&pair},enc={0};
    if(!CryptProtectData(&in,L"AllyPad",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&enc))return false;
    LSTATUS result=RegSetKeyValueW(HKEY_CURRENT_USER,bondPath,bondValue(),REG_BINARY,enc.pbData,enc.cbData);
    LocalFree(enc.pbData);return result==ERROR_SUCCESS;
}
static bool forgetPair(void){
    LSTATUS err=RegDeleteKeyValueW(HKEY_CURRENT_USER,bondPath,bondValue());
    if(err!=ERROR_SUCCESS && err!=ERROR_FILE_NOT_FOUND && err!=ERROR_PATH_NOT_FOUND) return false;
    SecureZeroMemory(&pair,sizeof(pair));savedOK=1;return true;
}
static void identify(void){
    wchar_t name[32]={0};DWORD n=COUNT(name);
    if(!GetComputerNameW(name,&n)) wcscpy(name,HOST?L"Laptop":L"Ally");
    memcpy(machine,name,sizeof(machine));
    BLUETOOTH_FIND_RADIO_PARAMS p={sizeof(p)};
    HANDLE r=NULL;
    HBLUETOOTH_RADIO_FIND find=BluetoothFindFirstRadio(&p,&r);
    if(find){
        BLUETOOTH_RADIO_INFO info={0}; info.dwSize=sizeof(info);
        if(!BluetoothGetRadioInfo(r,&info))radio=info.address.ullLong;
        CloseHandle(r);BluetoothFindRadioClose(find);
    }
}

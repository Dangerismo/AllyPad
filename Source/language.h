#ifndef ALLYPAD_LANGUAGE_H
#define ALLYPAD_LANGUAGE_H
#include <stdbool.h>
#include <wchar.h>
// Only the UI thread chooses a language. Workers report IDs rather than rendered text.
typedef enum {
    AP_Empty,
    #define AP_TEXT(key,de,en) AP_##key,
    #include "messages.inc"
    #undef AP_TEXT
    AP_TextCount
} TextId;
static const wchar_t *const textTable[AP_TextCount][2]={
    {L"",L""},
    #define AP_TEXT(key,de,en) {de,en},
    #include "messages.inc"
    #undef AP_TEXT
};
static bool appEnglish,keyboardEnglish,layoutChosen;
static const wchar_t *tr(TextId id){
    return textTable[(unsigned)id<AP_TextCount?id:AP_Empty][appEnglish?1:0];
}
static void selectLanguages(unsigned pref,unsigned keys,bool windowsGerman){
    appEnglish=pref<2 ? pref==1 : !windowsGerman;
    layoutChosen=keys<2;
    keyboardEnglish=layoutChosen ? keys==1 : appEnglish;
}
static void changeLanguage(void){
    appEnglish=!appEnglish;
    if(!layoutChosen)keyboardEnglish=appEnglish;
}
static const wchar_t *languageButton(void){return appEnglish?L"Deutsch":L"English";}
static void localDecimal(wchar_t *value){
    if(!appEnglish){
        wchar_t *point=wcschr(value,L'.');
        if(point)*point=L',';
    }
}
#endif

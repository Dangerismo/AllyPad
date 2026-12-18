#include "ally_link.h"
#include "language.h"
#include "fpsgraph.h"
#include "handoff.h"
#pragma pack(push,1)
typedef struct {
    uint32_t version;
    uint8_t secret[32];
    uint64_t radio;
    uint32_t ip;
    uint8_t preferBT;
    uint16_t name[32];
    WakeList wake;
} Partner;
#pragma pack(pop)
#define PAIR_FORMAT 0x0202b21u
static Partner pair;
static bool paired(void){return pair.version==PAIR_FORMAT;}
enum { WAIT,COMPARE,LIVE };
typedef struct {
    int phase,found,hz,online,padOK,rumble,otherOK,fg,bt,ready,blocked,volume,muted,radioOK,touchOnly,power;
    int desktop,textFocus,pmState,fps,closeState;
    unsigned code;
    VideoWire video;
    Pad pad;
    bool graphOK,fnOK; Graph graph;
    Sensors stats;
    double rtt;
    LinkView link;
    TextId error; int errorCode;
} Status;
static Status shown;
typedef struct {bool bluetooth; DWORD ip; BTH_ADDR address;} Config;
static Config config;
static KeyQueue keys;
static uint16_t localFn; // Set and sampled under guard together with keys.
static uint16_t machine[32];
static uint64_t radio;
static volatile LONG savedOK=1;
// Access outgoing fields only inside guard. A local host confirmation blocks
// all remote input until it has been resolved at the actual laptop.
static VideoWire videoOut;
static volatile LONG videoPID,videoStop,videoPrompt;
static bool streamingFocus(void){
#ifdef _WIN32
    DWORD owner=0,stream=(DWORD)videoPID;
    HWND fg=stream?GetForegroundWindow():NULL;
    return fg && GetWindowThreadProcessId(fg,&owner) && owner==stream;
#else
    return videoPID!=0;
#endif
}

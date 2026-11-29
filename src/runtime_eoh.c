/* Eyes of Heaven (CUSA04909) imports that Dragon's Crown Pro never needed.
 *
 * The console is the same one runtime_services.c describes: offline, signed out of PSN, no
 * camera, microphone, keyboard or mouse, no screenshots or streaming. Each entry is a deliberate
 * contract for that console, and every first call is logged so a boot log shows which ones the
 * game really reaches. AJM (AT9 audio decoding) and the PNG/JPEG codecs are reported as
 * unavailable for now: they are the next real implementations, not permanent stubs. */
#define _GNU_SOURCE
#include "runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>
#ifdef _WIN32
#include <windows.h>
#include "compat_win.h"
#endif

#define ORBIS_OK 0
#define KERNEL_ERR(n) ((int32_t)(UINT32_C(0x80020000)|(n)))
#define NP_SIGNED_OUT ((int32_t)0x80550006)
#define NET_ENETUNREACH ((int32_t)0x80410133)
#define DIALOG_NOT_SUPPORTED ((int32_t)0x80B80006)
#define APPCONTENT_NO_ADDCONT ((int32_t)0x80D90007)
#define TROPHY_NOT_AVAILABLE ((int32_t)0x8055160F)
#define RTC_INVALID_VALUE ((int32_t)0x80B50002)
#define HTTP_INVALID_VALUE ((int32_t)0x804311FE)
#define VOICE_QOS_NOT_AVAILABLE ((int32_t)0x804E0801)
/* 0x80BC0001 is BUSY: Eyes of Heaven retries a busy keyboard forever, so "not available" is CONNECTION_FAILED. */
#define IME_NOT_AVAILABLE ((int32_t)0x80BC0004)
#define IME_BUSY ((int32_t)0x80BC0001)
#define IME_NOT_OPENED ((int32_t)0x80BC0002)
#define IME_INVALID_ADDRESS ((int32_t)0x80BC0031)
#define AJM_NOT_AVAILABLE ((int32_t)0x80930005)
#define PNGDEC_NOT_AVAILABLE ((int32_t)0x80690001)
#define PNGENC_NOT_AVAILABLE ((int32_t)0x80690101)
#define JPEGDEC_NOT_AVAILABLE ((int32_t)0x80650001)
#define JPEGENC_NOT_AVAILABLE ((int32_t)0x80650101)
#define DIALOG_STATUS_INITIALIZED 1

static atomic_int next_id=1;
static int32_t new_id(void) { return atomic_fetch_add(&next_id,1); }

/* One line per function the first time the game reaches it. */
#define ONCE(what) do { static atomic_flag seen=ATOMIC_FLAG_INIT; \
    if (!atomic_flag_test_and_set(&seen)) printf("EoH: %s\n",what); } while (0)

#define RETURNS(fn,value,what) static ABI int32_t fn(void) { ONCE(what); return value; }

/* ---- libkernel ---- */
static ABI int32_t flexible_available(uint64_t *size) {
    if (!size) return KERNEL_ERR(14);
    *size=UINT64_C(448)*1024*1024; /* the whole budget: DCP's runtime does not account it per call */
    return ORBIS_OK;
}
typedef struct { int64_t t; int32_t west_sec, dst_sec; } GuestTimesec;
typedef struct { int32_t minuteswest, dsttime; } GuestTimezone;
static int32_t utc_offset_seconds(time_t t) {
#ifdef _WIN32
    return (int32_t)compat_utc_offset(t);
#else
    struct tm local; localtime_r(&t,&local); return (int32_t)local.tm_gmtoff;
#endif
}
static ABI int32_t utc_to_local(int64_t utc,int64_t *local,GuestTimesec *st,uint64_t *dst) {
    int32_t west=utc_offset_seconds((time_t)utc);
    if (local) *local=utc+west;
    if (st) { st->t=utc; st->west_sec=west; st->dst_sec=0; }
    if (dst) *dst=0;
    return ORBIS_OK;
}
static ABI int32_t local_to_utc(int64_t local,int64_t unused,int64_t *utc,GuestTimezone *tz,int32_t *dst) {
    (void)unused;
    if (!tz) return KERNEL_ERR(22);
    int32_t west=utc_offset_seconds((time_t)local);
    tz->minuteswest=-west/60; tz->dsttime=0;
    if (utc) *utc=local-west;
    if (dst) *dst=0;
    return ORBIS_OK;
}
static ABI int32_t kernel_fchmod(int32_t fd,uint16_t mode) { (void)fd; (void)mode; return ORBIS_OK; }
static ABI int64_t kernel_getdents(int32_t fd,char *buffer,uint64_t size) {
    int64_t r=runtime_file_getdents(fd,buffer,size,NULL);
    return r<0 ? KERNEL_ERR(runtime_guest_errno((int)-r)) : r;
}
/* C++ unwinding has no module records here, as in runtime_kernel.c's sceKernelGetModuleInfoFromAddr. */
static ABI int32_t module_info_for_unwind(uint64_t address,int32_t flags,void *info) {
    (void)address; (void)flags;
    ONCE("sceKernelGetModuleInfoForUnwind: no module records (C++ exceptions are not supported)");
    return info ? KERNEL_ERR(3) : KERNEL_ERR(14);
}
static ABI int32_t kernel_sleep(uint32_t seconds) {
#ifdef _WIN32
    Sleep(seconds*1000u);
#else
    struct timespec ts={(time_t)seconds,0};
    while (nanosleep(&ts,&ts)) {}
#endif
    return ORBIS_OK;
}
static ABI int32_t pthread_thread_id(void) {
#ifdef _WIN32
    return (int32_t)GetCurrentThreadId();
#else
    return (int32_t)gettid();
#endif
}

/* ---- Offline PSN: contexts exist, every request is signed out ---- */
static ABI int32_t np_context(void) { return new_id(); }
RETURNS(np_signed_out_tus,NP_SIGNED_OUT,"NpTus/Tss: signed out")
RETURNS(np_signed_out_score,NP_SIGNED_OUT,"NpScore: signed out")
RETURNS(np_signed_out_matching,NP_SIGNED_OUT,"NpMatching2: signed out")
RETURNS(np_signed_out_manager,NP_SIGNED_OUT,"NpManager: signed out")
RETURNS(np_signed_out_utility,NP_SIGNED_OUT,"NpUtility: signed out")
RETURNS(np_signed_out_webapi,NP_SIGNED_OUT,"NpWebApi: signed out")
RETURNS(voice_qos_unavailable,VOICE_QOS_NOT_AVAILABLE,"VoiceQoS: voice chat is not available")
RETURNS(net_unreachable,NET_ENETUNREACH,"sceNetGetpeername: network unreachable")

/* ---- Absent system features: accepted and ignored ---- */
static ABI int32_t ok(void) { return ORBIS_OK; }
static ABI int32_t netctl_result(int32_t event,int32_t *error) {
    (void)event;
    if (error) *error=0;
    return ORBIS_OK;
}
static ABI int32_t system_param_string(int32_t id,char *buffer,uint64_t size) {
    (void)id;
    if (!buffer || !size) return (int32_t)0x80A10003;
    snprintf(buffer,size,"%s","PS4");
    return ORBIS_OK;
}

/* ---- Dialogs that need PSN: they initialize, never open ---- */
static ABI int32_t dialog_status(void) { return DIALOG_STATUS_INITIALIZED; }
RETURNS(dialog_open,DIALOG_NOT_SUPPORTED,"PSN dialog: not available offline")

/* ---- Features reported as missing ---- */
RETURNS(addcont_info,APPCONTENT_NO_ADDCONT,"AppContent: no additional content installed")
RETURNS(trophy_icon,TROPHY_NOT_AVAILABLE,"NpTrophy: icons and group info not available")
RETURNS(rtc_parse,RTC_INVALID_VALUE,"sceRtcParse*: not implemented")
RETURNS(http_escape,HTTP_INVALID_VALUE,"sceHttpUriEscape: not implemented")
RETURNS(ime_unavailable,IME_NOT_AVAILABLE,"Ime: on-screen keyboard not available")
/* The USB keyboard opens like a keyboard that is plugged in and never types: the game's startup waits for this to succeed. */
static atomic_int ime_keyboard_open;
static ABI int32_t ime_keyboard_open_fn(int32_t user,const void *param) {
    (void)user;
    if (!param) return IME_INVALID_ADDRESS;
    if (atomic_exchange(&ime_keyboard_open,1)) return IME_BUSY;
    ONCE("Ime: USB keyboard opened (no key events)");
    return ORBIS_OK;
}
static ABI int32_t ime_keyboard_close_fn(int32_t user) {
    (void)user;
    return atomic_exchange(&ime_keyboard_open,0) ? ORBIS_OK : IME_NOT_OPENED;
}
RETURNS(ajm_unavailable,AJM_NOT_AVAILABLE,"Ajm: AT9 decoding not implemented yet")
RETURNS(pngdec_unavailable,PNGDEC_NOT_AVAILABLE,"PngDec: not implemented yet")
RETURNS(pngenc_unavailable,PNGENC_NOT_AVAILABLE,"PngEnc: not implemented yet")
RETURNS(jpegdec_unavailable,JPEGDEC_NOT_AVAILABLE,"JpegDec: not implemented yet")
RETURNS(jpegenc_unavailable,JPEGENC_NOT_AVAILABLE,"JpegEnc: not implemented yet")

static const RuntimeExport exports[]={
    {"sceKernelAvailableFlexibleMemorySize",flexible_available},
    {"sceKernelConvertUtcToLocaltime",utc_to_local}, {"sceKernelConvertLocaltimeToUtc",local_to_utc},
    {"sceKernelFchmod",kernel_fchmod}, {"sceKernelGetdents",kernel_getdents},
    {"sceKernelGetModuleInfoForUnwind",module_info_for_unwind}, {"sceKernelSleep",kernel_sleep},
    {"scePthreadGetthreadid",pthread_thread_id},

    {"sceNpTusCreateNpTitleCtx",np_context}, {"sceNpTssCreateNpTitleCtx",np_context},
    {"sceNpTusAddAndGetVariable",np_signed_out_tus}, {"sceNpTusAddAndGetVariableVUser",np_signed_out_tus},
    {"sceNpTusDeleteMultiSlotData",np_signed_out_tus}, {"sceNpTusDeleteMultiSlotDataAsync",np_signed_out_tus},
    {"sceNpTusDeleteMultiSlotDataVUser",np_signed_out_tus}, {"sceNpTusGetData",np_signed_out_tus},
    {"sceNpTusGetDataAsync",np_signed_out_tus}, {"sceNpTusGetDataVUser",np_signed_out_tus},
    {"sceNpTusGetMultiSlotVariable",np_signed_out_tus}, {"sceNpTusGetMultiSlotVariableVUser",np_signed_out_tus},
    {"sceNpTusSetData",np_signed_out_tus}, {"sceNpTusSetDataAsync",np_signed_out_tus},
    {"sceNpTusSetDataVUser",np_signed_out_tus}, {"sceNpTusSetMultiSlotVariable",np_signed_out_tus},
    {"sceNpTusSetMultiSlotVariableVUser",np_signed_out_tus},
    {"sceNpScoreGetFriendsRanking",np_signed_out_score}, {"sceNpScoreGetFriendsRankingAsync",np_signed_out_score},
    {"sceNpScoreGetGameDataAsync",np_signed_out_score}, {"sceNpScoreGetRankingByNpId",np_signed_out_score},
    {"sceNpScoreGetRankingByNpIdAsync",np_signed_out_score}, {"sceNpScoreGetRankingByRangeAsync",np_signed_out_score},
    {"sceNpScoreRecordGameDataAsync",np_signed_out_score},
    {"sceNpMatching2GetRoomMemberDataExternalList",np_signed_out_matching},
    {"sceNpMatching2GetUserInfoList",np_signed_out_matching},
    {"sceNpMatching2SignalingGetConnectionInfo",np_signed_out_matching},
    /* Also listed by runtime_online.cpp and runtime_matching2.cpp, which only bind for DCP's online play. */
    {"sceNpMatching2GetRoomDataExternalList",np_signed_out_matching},
    {"sceNpMatching2GetRoomDataInternal",np_signed_out_matching},
    {"sceNpMatching2GetRoomMemberDataInternal",np_signed_out_matching},
    {"sceNpMatching2SetUserInfo",np_signed_out_matching},
    {"sceNpMatching2RegisterRoomMessageCallback",np_signed_out_matching},
    {"sceNpMatching2SendRoomMessage",np_signed_out_matching},
    {"sceNpMatching2SendRoomChatMessage",np_signed_out_matching},
    {"sceNpWordFilterCreateAsyncRequest",np_context}, {"sceNpWordFilterPollAsync",np_signed_out_utility},
    {"sceNpGetUserIdByOnlineId",np_signed_out_manager}, {"sceNpInGameMessagePrepare",np_signed_out_manager},
    {"sceNpInGameMessageSendData",np_signed_out_manager},
    {"sceNpLookupCreateRequest",np_context}, {"sceNpWordFilterCreateTitleCtx",np_context},
    {"sceNpWordFilterCensorComment",np_signed_out_utility}, {"sceNpBandwidthTestGetStatus",np_signed_out_utility},
    {"sceNpWebApiCreateServicePushEventFilter",np_signed_out_webapi},
    {"sceNpWebApiDeleteServicePushEventFilter",np_signed_out_webapi},
    {"sceNpWebApiRegisterServicePushEventCallback",np_signed_out_webapi},
    {"sceNpWebApiUnregisterServicePushEventCallback",np_signed_out_webapi},
    {"sceVoiceQoSInit",ok}, {"sceVoiceQoSEnd",ok},
    {"sceVoiceQoSConnect",voice_qos_unavailable}, {"sceVoiceQoSDisconnect",voice_qos_unavailable},
    {"sceVoiceQoSCreateLocalEndpoint",voice_qos_unavailable}, {"sceVoiceQoSDeleteLocalEndpoint",voice_qos_unavailable},
    {"sceVoiceQoSCreateRemoteEndpoint",voice_qos_unavailable}, {"sceVoiceQoSDeleteRemoteEndpoint",voice_qos_unavailable},
    {"sceVoiceQoSGetLocalEndpointAttribute",voice_qos_unavailable},
    {"sceVoiceQoSSetLocalEndpointAttribute",voice_qos_unavailable},
    {"sceVoiceQoSGetStatus",voice_qos_unavailable}, {"sceVoiceQoSReadPacket",voice_qos_unavailable},
    {"sceVoiceQoSWritePacket",voice_qos_unavailable},
    {"sceNetGetpeername",net_unreachable},
    {"sceNetCtlInit",ok}, {"sceNetCtlTerm",ok}, {"sceNetCtlGetResult",netctl_result},

    {"sceInvitationDialogInitialize",ok}, {"sceInvitationDialogTerminate",ok},
    {"sceInvitationDialogClose",ok}, {"sceInvitationDialogUpdateStatus",dialog_status},
    {"sceInvitationDialogOpen",dialog_open}, {"sceInvitationDialogGetResult",dialog_open},
    {"sceNpFriendListDialogInitialize",ok}, {"sceNpFriendListDialogTerminate",ok},
    {"sceNpFriendListDialogClose",ok}, {"sceNpFriendListDialogUpdateStatus",dialog_status},
    {"sceNpFriendListDialogOpen",dialog_open},
    {"sceGameCustomDataDialogInitialize",ok}, {"sceGameCustomDataDialogTerminate",ok},
    {"sceGameCustomDataDialogUpdateStatus",dialog_status},
    {"sceGameCustomDataDialogOpen",dialog_open}, {"sceGameCustomDataDialogGetResult",dialog_open},
    {"sceNpSnsFacebookDialogUpdateStatus",dialog_status},
    {"sceNpSnsFacebookDialogOpen",dialog_open}, {"sceNpSnsFacebookDialogGetResult",dialog_open},
    {"sceNpProfileDialogClose",ok}, {"sceNpCommerceDialogClose",ok}, {"sceNpCommerceDialogGetResult",dialog_open},

    {"sceSharePlayInitialize",ok}, {"sceSharePlayTerminate",ok}, {"sceSharePlaySetProhibition",ok},
    {"sceRemoteplayTerminate",ok}, {"sceRemoteplayApprove",ok}, {"sceRemoteplayProhibit",ok},
    {"sceScreenShotEnable",ok}, {"sceScreenShotDisable",ok}, {"sceScreenShotSetParam",ok},
    {"sceScreenShotSetOverlayImage",ok}, {"sceVideoRecordingSetInfo",ok},
    {"sceGameLiveStreamingEnableLiveStreaming",ok}, {"sceAudioOutSetMixLevelPadSpk",ok},
    {"sceSystemServiceParamGetString",system_param_string},
    {"sceAppContentAddcontUnmount",ok}, {"sceAppContentGetAddcontInfo",addcont_info},
    {"sceAppContentGetEntitlementKey",addcont_info},
    {"sceNpTrophyGetGameIcon",trophy_icon}, {"sceNpTrophyGetGroupIcon",trophy_icon},
    {"sceNpTrophyGetTrophyIcon",trophy_icon}, {"sceNpTrophyGetGroupInfo",trophy_icon},
    {"sceRtcParseDateTime",rtc_parse}, {"sceRtcParseRFC3339",rtc_parse},
    {"sceHttpUriEscape",http_escape},

    {"sceImeParamInit",ok}, {"sceImeOpen",ime_unavailable}, {"sceImeClose",ok}, {"sceImeUpdate",ok},
    {"sceImeSetText",ime_unavailable}, {"sceImeSetCaret",ime_unavailable}, {"sceImeGetPanelSize",ime_unavailable},
    {"sceImeKeyboardOpen",ime_keyboard_open_fn}, {"sceImeKeyboardClose",ime_keyboard_close_fn},
    {"sceAjmInitialize",ajm_unavailable}, {"sceAjmFinalize",ok}, {"sceAjmModuleRegister",ajm_unavailable},
    {"sceAjmModuleUnregister",ok}, {"sceAjmInstanceCreate",ajm_unavailable}, {"sceAjmInstanceDestroy",ok},
    {"sceAjmBatchJobControlBufferRa",ajm_unavailable}, {"sceAjmBatchJobRunBufferRa",ajm_unavailable},
    {"sceAjmBatchStartBuffer",ajm_unavailable}, {"sceAjmBatchWait",ajm_unavailable},
    {"scePngDecQueryMemorySize",pngdec_unavailable}, {"scePngDecCreate",pngdec_unavailable},
    {"scePngDecParseHeader",pngdec_unavailable}, {"scePngDecDecode",pngdec_unavailable}, {"scePngDecDelete",ok},
    {"scePngEncQueryMemorySize",pngenc_unavailable}, {"scePngEncCreate",pngenc_unavailable},
    {"scePngEncEncode",pngenc_unavailable}, {"scePngEncDelete",ok},
    {"sceJpegDecQueryMemorySize",jpegdec_unavailable}, {"sceJpegDecCreate",jpegdec_unavailable},
    {"sceJpegDecParseHeader",jpegdec_unavailable}, {"sceJpegDecDecode",jpegdec_unavailable}, {"sceJpegDecDelete",ok},
    {"sceJpegEncQueryMemorySize",jpegenc_unavailable}, {"sceJpegEncCreate",jpegenc_unavailable},
    {"sceJpegEncEncode",jpegenc_unavailable}, {"sceJpegEncDelete",ok},
};
uintptr_t runtime_eoh_resolve(const char *name) { return RUNTIME_LOOKUP(exports,name); }

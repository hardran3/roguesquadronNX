#include "recomp.h"

#ifdef __cplusplus
extern "C" {
#endif

void prout_bounded_00000000(uint8_t* rdram, recomp_context* ctx);
void rs64_patches_sanity(uint8_t* rdram, recomp_context* ctx);
void getNpcCurrentHealth(uint8_t* rdram, recomp_context* ctx);
void recomp_printf(uint8_t* rdram, recomp_context* ctx);
void initFactor5Mutex(uint8_t* rdram, recomp_context* ctx);
void osSendMesg_recomp(uint8_t* rdram, recomp_context* ctx);
void setNpcHealth(uint8_t* rdram, recomp_context* ctx);
void getNpcMissingHealth(uint8_t* rdram, recomp_context* ctx);
void osCreateMesgQueue_recomp(uint8_t* rdram, recomp_context* ctx);
void emitProfilerBarSegment(uint8_t* rdram, recomp_context* ctx);
void dealDamageToNpc(uint8_t* rdram, recomp_context* ctx);
void getNpcHealthPercentage(uint8_t* rdram, recomp_context* ctx);
void rs64_host_puts(uint8_t* rdram, recomp_context* ctx);
void rs64_host_ram_ok(uint8_t* rdram, recomp_context* ctx);

#ifdef __cplusplus
}
#endif

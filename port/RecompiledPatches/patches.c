#include "recomp.h"
#include "funcs.h"

extern uint32_t builtin_base_event_index;
#define base_event_index builtin_base_event_index

RECOMP_FUNC void prout_bounded_00000000(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801000: beq         $a2, $zero, L_8080105C
    if (ctx->r6 == 0) {
        // 0x80801004: or          $v0, $a0, $zero
        ctx->r2 = ctx->r4 | 0;
            goto L_8080105C;
    }
    // 0x80801004: or          $v0, $a0, $zero
    ctx->r2 = ctx->r4 | 0;
    // 0x80801008: lui         $a0, 0x8080
    ctx->r4 = S32(0X8080 << 16);
    // 0x8080100C: lw          $t2, 0x1494($a0)
    ctx->r10 = MEM_W(ctx->r4, 0X1494);
    // 0x80801010: lui         $t1, 0x8080
    ctx->r9 = S32(0X8080 << 16);
    // 0x80801014: addu        $a2, $a2, $t2
    ctx->r6 = ADD32(ctx->r6, ctx->r10);
    // 0x80801018: or          $v1, $t2, $zero
    ctx->r3 = ctx->r10 | 0;
    // 0x8080101C: or          $t0, $zero, $zero
    ctx->r8 = 0 | 0;
    // 0x80801020: b           L_80801044
    // 0x80801024: addiu       $t1, $t1, 0x1498
    ctx->r9 = ADD32(ctx->r9, 0X1498);
        goto L_80801044;
    // 0x80801024: addiu       $t1, $t1, 0x1498
    ctx->r9 = ADD32(ctx->r9, 0X1498);
L_80801028:
    // 0x80801028: subu        $a3, $v1, $t2
    ctx->r7 = SUB32(ctx->r3, ctx->r10);
    // 0x8080102C: addu        $a3, $a1, $a3
    ctx->r7 = ADD32(ctx->r5, ctx->r7);
    // 0x80801030: lb          $t0, -0x1($a3)
    ctx->r8 = MEM_B(ctx->r7, -0X1);
    // 0x80801034: addu        $a3, $t1, $v1
    ctx->r7 = ADD32(ctx->r9, ctx->r3);
    // 0x80801038: sb          $t0, -0x1($a3)
    MEM_B(-0X1, ctx->r7) = ctx->r8;
    // 0x8080103C: beq         $v1, $a2, L_80801058
    if (ctx->r3 == ctx->r6) {
        // 0x80801040: addiu       $t0, $zero, 0x1
        ctx->r8 = ADD32(0, 0X1);
            goto L_80801058;
    }
    // 0x80801040: addiu       $t0, $zero, 0x1
    ctx->r8 = ADD32(0, 0X1);
L_80801044:
    // 0x80801044: sltiu       $a3, $v1, 0x7FF
    ctx->r7 = ctx->r3 < 0X7FF ? 1 : 0;
    // 0x80801048: bnel        $a3, $zero, L_80801028
    if (ctx->r7 != 0) {
        // 0x8080104C: addiu       $v1, $v1, 0x1
        ctx->r3 = ADD32(ctx->r3, 0X1);
            goto L_80801028;
    }
    goto skip_0;
    // 0x8080104C: addiu       $v1, $v1, 0x1
    ctx->r3 = ADD32(ctx->r3, 0X1);
    skip_0:
    // 0x80801050: beq         $t0, $zero, L_8080105C
    if (ctx->r8 == 0) {
        // 0x80801054: nop
    
            goto L_8080105C;
    }
    // 0x80801054: nop

L_80801058:
    // 0x80801058: sw          $v1, 0x1494($a0)
    MEM_W(0X1494, ctx->r4) = ctx->r3;
L_8080105C:
    // 0x8080105C: jr          $ra
    // 0x80801060: nop

    return;
    // 0x80801060: nop

;}
RECOMP_FUNC void rs64_patches_sanity(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801484: lui         $v0, 0x5253
    ctx->r2 = S32(0X5253 << 16);
    // 0x80801488: jr          $ra
    // 0x8080148C: addiu       $v0, $v0, 0x3634
    ctx->r2 = ADD32(ctx->r2, 0X3634);
    return;
    // 0x8080148C: addiu       $v0, $v0, 0x3634
    ctx->r2 = ADD32(ctx->r2, 0X3634);
;}
RECOMP_FUNC void getNpcCurrentHealth(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x808011A4: lbu         $v1, 0x1A7($a0)
    ctx->r3 = MEM_BU(ctx->r4, 0X1A7);
    // 0x808011A8: beq         $v1, $zero, L_808011B8
    if (ctx->r3 == 0) {
        // 0x808011AC: lw          $v0, 0x190($a0)
        ctx->r2 = MEM_W(ctx->r4, 0X190);
            goto L_808011B8;
    }
    // 0x808011AC: lw          $v0, 0x190($a0)
    ctx->r2 = MEM_W(ctx->r4, 0X190);
    // 0x808011B0: jr          $ra
    // 0x808011B4: nop

    return;
    // 0x808011B4: nop

L_808011B8:
    // 0x808011B8: addiu       $sp, $sp, -0x18
    ctx->r29 = ADD32(ctx->r29, -0X18);
    // 0x808011BC: lui         $v1, 0x8013
    ctx->r3 = S32(0X8013 << 16);
    // 0x808011C0: sw          $s0, 0x10($sp)
    MEM_W(0X10, ctx->r29) = ctx->r16;
    // 0x808011C4: lw          $s0, 0x7CE4($v1)
    ctx->r16 = MEM_W(ctx->r3, 0X7CE4);
    // 0x808011C8: lui         $v1, 0x8000
    ctx->r3 = S32(0X8000 << 16);
    // 0x808011CC: sll         $s0, $s0, 2
    ctx->r16 = S32(ctx->r16 << 2);
    // 0x808011D0: addu        $s0, $s0, $v0
    ctx->r16 = ADD32(ctx->r16, ctx->r2);
    // 0x808011D4: lui         $v0, 0xFF80
    ctx->r2 = S32(0XFF80 << 16);
    // 0x808011D8: and         $v0, $s0, $v0
    ctx->r2 = ctx->r16 & ctx->r2;
    // 0x808011DC: beq         $v0, $v1, L_808011F4
    if (ctx->r2 == ctx->r3) {
        // 0x808011E0: sw          $ra, 0x14($sp)
        MEM_W(0X14, ctx->r29) = ctx->r31;
            goto L_808011F4;
    }
    // 0x808011E0: sw          $ra, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r31;
    // 0x808011E4: jal         0x8F000004
    // 0x808011E8: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x808011E8: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    after_0:
    // 0x808011EC: beq         $v0, $zero, L_808011FC
    if (ctx->r2 == 0) {
        // 0x808011F0: lw          $ra, 0x14($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X14);
            goto L_808011FC;
    }
    // 0x808011F0: lw          $ra, 0x14($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X14);
L_808011F4:
    // 0x808011F4: lw          $v0, 0x0($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X0);
    // 0x808011F8: lw          $ra, 0x14($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X14);
L_808011FC:
    // 0x808011FC: lw          $s0, 0x10($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X10);
    // 0x80801200: jr          $ra
    // 0x80801204: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
    return;
    // 0x80801204: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
;}
RECOMP_FUNC void recomp_printf(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801404: addiu       $sp, $sp, -0x30
    ctx->r29 = ADD32(ctx->r29, -0X30);
    // 0x80801408: addiu       $v0, $sp, 0x34
    ctx->r2 = ADD32(ctx->r29, 0X34);
    // 0x8080140C: sw          $s0, 0x24($sp)
    MEM_W(0X24, ctx->r29) = ctx->r16;
    // 0x80801410: sw          $a2, 0x38($sp)
    MEM_W(0X38, ctx->r29) = ctx->r6;
    // 0x80801414: lui         $s0, 0x8080
    ctx->r16 = S32(0X8080 << 16);
    // 0x80801418: or          $a2, $a0, $zero
    ctx->r6 = ctx->r4 | 0;
    // 0x8080141C: lui         $a0, 0x8080
    ctx->r4 = S32(0X8080 << 16);
    // 0x80801420: sw          $s1, 0x28($sp)
    MEM_W(0X28, ctx->r29) = ctx->r17;
    // 0x80801424: sw          $a1, 0x34($sp)
    MEM_W(0X34, ctx->r29) = ctx->r5;
    // 0x80801428: sw          $a3, 0x3C($sp)
    MEM_W(0X3C, ctx->r29) = ctx->r7;
    // 0x8080142C: lui         $s1, 0x8080
    ctx->r17 = S32(0X8080 << 16);
    // 0x80801430: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
    // 0x80801434: addiu       $a1, $s0, 0x1498
    ctx->r5 = ADD32(ctx->r16, 0X1498);
    // 0x80801438: addiu       $a0, $a0, 0x1000
    ctx->r4 = ADD32(ctx->r4, 0X1000);
    // 0x8080143C: sw          $ra, 0x2C($sp)
    MEM_W(0X2C, ctx->r29) = ctx->r31;
    // 0x80801440: sw          $zero, 0x1494($s1)
    MEM_W(0X1494, ctx->r17) = 0;
    // 0x80801444: jal         0x80000000
    // 0x80801448: sw          $v0, 0x10($sp)
    MEM_W(0X10, ctx->r29) = ctx->r2;
    _Printf(rdram, ctx);
        goto after_0;
    // 0x80801448: sw          $v0, 0x10($sp)
    MEM_W(0X10, ctx->r29) = ctx->r2;
    after_0:
    // 0x8080144C: bltz        $v0, L_80801474
    if (SIGNED(ctx->r2) < 0) {
        // 0x80801450: lw          $ra, 0x2C($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X2C);
            goto L_80801474;
    }
    // 0x80801450: lw          $ra, 0x2C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X2C);
    // 0x80801454: lw          $v1, 0x1494($s1)
    ctx->r3 = MEM_W(ctx->r17, 0X1494);
    // 0x80801458: addiu       $a0, $s0, 0x1498
    ctx->r4 = ADD32(ctx->r16, 0X1498);
    // 0x8080145C: addu        $v1, $v1, $a0
    ctx->r3 = ADD32(ctx->r3, ctx->r4);
    // 0x80801460: sw          $v0, 0x18($sp)
    MEM_W(0X18, ctx->r29) = ctx->r2;
    // 0x80801464: jal         0x8F000000
    // 0x80801468: sb          $zero, 0x0($v1)
    MEM_B(0X0, ctx->r3) = 0;
    rs64_host_puts(rdram, ctx);
        goto after_1;
    // 0x80801468: sb          $zero, 0x0($v1)
    MEM_B(0X0, ctx->r3) = 0;
    after_1:
    // 0x8080146C: lw          $v0, 0x18($sp)
    ctx->r2 = MEM_W(ctx->r29, 0X18);
    // 0x80801470: lw          $ra, 0x2C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X2C);
L_80801474:
    // 0x80801474: lw          $s1, 0x28($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X28);
    // 0x80801478: lw          $s0, 0x24($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X24);
    // 0x8080147C: jr          $ra
    // 0x80801480: addiu       $sp, $sp, 0x30
    ctx->r29 = ADD32(ctx->r29, 0X30);
    return;
    // 0x80801480: addiu       $sp, $sp, 0x30
    ctx->r29 = ADD32(ctx->r29, 0X30);
;}
RECOMP_FUNC void initFactor5Mutex(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801064: lui         $v0, 0x8080
    ctx->r2 = S32(0X8080 << 16);
    // 0x80801068: lw          $v1, 0x1490($v0)
    ctx->r3 = MEM_W(ctx->r2, 0X1490);
    // 0x8080106C: beq         $v1, $zero, L_8080107C
    if (ctx->r3 == 0) {
        // 0x80801070: addiu       $v1, $zero, 0x1
        ctx->r3 = ADD32(0, 0X1);
            goto L_8080107C;
    }
    // 0x80801070: addiu       $v1, $zero, 0x1
    ctx->r3 = ADD32(0, 0X1);
    // 0x80801074: jr          $ra
    // 0x80801078: nop

    return;
    // 0x80801078: nop

L_8080107C:
    // 0x8080107C: addiu       $sp, $sp, -0x18
    ctx->r29 = ADD32(ctx->r29, -0X18);
    // 0x80801080: sw          $s0, 0x10($sp)
    MEM_W(0X10, ctx->r29) = ctx->r16;
    // 0x80801084: lui         $s0, 0x8014
    ctx->r16 = S32(0X8014 << 16);
    // 0x80801088: ori         $a1, $s0, 0x99A8
    ctx->r5 = ctx->r16 | 0X99A8;
    // 0x8080108C: addiu       $a0, $a1, -0x18
    ctx->r4 = ADD32(ctx->r5, -0X18);
    // 0x80801090: addiu       $a2, $zero, 0x1
    ctx->r6 = ADD32(0, 0X1);
    // 0x80801094: sw          $ra, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r31;
    // 0x80801098: jal         0x80000000
    // 0x8080109C: sw          $v1, 0x1490($v0)
    MEM_W(0X1490, ctx->r2) = ctx->r3;
    osCreateMesgQueue_recomp(rdram, ctx);
        goto after_0;
    // 0x8080109C: sw          $v1, 0x1490($v0)
    MEM_W(0X1490, ctx->r2) = ctx->r3;
    after_0:
    // 0x808010A0: ori         $a0, $s0, 0x9990
    ctx->r4 = ctx->r16 | 0X9990;
    // 0x808010A4: or          $a2, $zero, $zero
    ctx->r6 = 0 | 0;
    // 0x808010A8: jal         0x80000000
    // 0x808010AC: or          $a1, $zero, $zero
    ctx->r5 = 0 | 0;
    osSendMesg_recomp(rdram, ctx);
        goto after_1;
    // 0x808010AC: or          $a1, $zero, $zero
    ctx->r5 = 0 | 0;
    after_1:
    // 0x808010B0: lw          $ra, 0x14($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X14);
    // 0x808010B4: lw          $s0, 0x10($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X10);
    // 0x808010B8: jr          $ra
    // 0x808010BC: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
    return;
    // 0x808010BC: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
;}
RECOMP_FUNC void setNpcHealth(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x808010C0: addiu       $sp, $sp, -0x28
    ctx->r29 = ADD32(ctx->r29, -0X28);
    // 0x808010C4: lui         $v0, 0x8013
    ctx->r2 = S32(0X8013 << 16);
    // 0x808010C8: sw          $s0, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r16;
    // 0x808010CC: lw          $s0, 0x7CE4($v0)
    ctx->r16 = MEM_W(ctx->r2, 0X7CE4);
    // 0x808010D0: lui         $v0, 0xFF80
    ctx->r2 = S32(0XFF80 << 16);
    // 0x808010D4: sll         $s0, $s0, 2
    ctx->r16 = S32(ctx->r16 << 2);
    // 0x808010D8: addu        $s0, $s0, $a1
    ctx->r16 = ADD32(ctx->r16, ctx->r5);
    // 0x808010DC: and         $v0, $s0, $v0
    ctx->r2 = ctx->r16 & ctx->r2;
    // 0x808010E0: lui         $v1, 0x8000
    ctx->r3 = S32(0X8000 << 16);
    // 0x808010E4: sw          $s3, 0x20($sp)
    MEM_W(0X20, ctx->r29) = ctx->r19;
    // 0x808010E8: sw          $s2, 0x1C($sp)
    MEM_W(0X1C, ctx->r29) = ctx->r18;
    // 0x808010EC: sw          $s1, 0x18($sp)
    MEM_W(0X18, ctx->r29) = ctx->r17;
    // 0x808010F0: sw          $ra, 0x24($sp)
    MEM_W(0X24, ctx->r29) = ctx->r31;
    // 0x808010F4: or          $s2, $a1, $zero
    ctx->r18 = ctx->r5 | 0;
    // 0x808010F8: or          $s1, $a0, $zero
    ctx->r17 = ctx->r4 | 0;
    // 0x808010FC: bne         $v0, $v1, L_80801168
    if (ctx->r2 != ctx->r3) {
        // 0x80801100: or          $s3, $a2, $zero
        ctx->r19 = ctx->r6 | 0;
            goto L_80801168;
    }
    // 0x80801100: or          $s3, $a2, $zero
    ctx->r19 = ctx->r6 | 0;
    // 0x80801104: lw          $v0, 0x0($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X0);
L_80801108:
    // 0x80801108: lbu         $v1, 0x1A7($s1)
    ctx->r3 = MEM_BU(ctx->r17, 0X1A7);
L_8080110C:
    // 0x8080110C: bne         $v1, $zero, L_80801144
    if (ctx->r3 != 0) {
        // 0x80801110: lw          $ra, 0x24($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X24);
            goto L_80801144;
    }
    // 0x80801110: lw          $ra, 0x24($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X24);
    // 0x80801114: sw          $s2, 0x190($s1)
    MEM_W(0X190, ctx->r17) = ctx->r18;
    // 0x80801118: lw          $v1, 0x54($s3)
    ctx->r3 = MEM_W(ctx->r19, 0X54);
    // 0x8080111C: lui         $a0, 0x8000
    ctx->r4 = S32(0X8000 << 16);
    // 0x80801120: beq         $v1, $a0, L_80801180
    if (ctx->r3 == ctx->r4) {
        // 0x80801124: lw          $ra, 0x24($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X24);
            goto L_80801180;
    }
    // 0x80801124: lw          $ra, 0x24($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X24);
    // 0x80801128: lw          $s3, 0x20($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X20);
    // 0x8080112C: lw          $s2, 0x1C($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X1C);
    // 0x80801130: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801134: sw          $v1, 0x194($s1)
    MEM_W(0X194, ctx->r17) = ctx->r3;
    // 0x80801138: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x8080113C: jr          $ra
    // 0x80801140: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
    return;
    // 0x80801140: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
L_80801144:
    // 0x80801144: or          $v1, $v0, $zero
    ctx->r3 = ctx->r2 | 0;
    // 0x80801148: lw          $s3, 0x20($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X20);
    // 0x8080114C: lw          $s2, 0x1C($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X1C);
    // 0x80801150: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801154: sw          $v0, 0x190($s1)
    MEM_W(0X190, ctx->r17) = ctx->r2;
    // 0x80801158: sw          $v1, 0x194($s1)
    MEM_W(0X194, ctx->r17) = ctx->r3;
    // 0x8080115C: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x80801160: jr          $ra
    // 0x80801164: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
    return;
    // 0x80801164: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
L_80801168:
    // 0x80801168: jal         0x8F000004
    // 0x8080116C: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x8080116C: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    after_0:
    // 0x80801170: bnel        $v0, $zero, L_80801108
    if (ctx->r2 != 0) {
        // 0x80801174: lw          $v0, 0x0($s0)
        ctx->r2 = MEM_W(ctx->r16, 0X0);
            goto L_80801108;
    }
    goto skip_0;
    // 0x80801174: lw          $v0, 0x0($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X0);
    skip_0:
    // 0x80801178: b           L_8080110C
    // 0x8080117C: lbu         $v1, 0x1A7($s1)
    ctx->r3 = MEM_BU(ctx->r17, 0X1A7);
        goto L_8080110C;
    // 0x8080117C: lbu         $v1, 0x1A7($s1)
    ctx->r3 = MEM_BU(ctx->r17, 0X1A7);
L_80801180:
    // 0x80801180: or          $v1, $v0, $zero
    ctx->r3 = ctx->r2 | 0;
    // 0x80801184: sw          $v0, 0x54($s3)
    MEM_W(0X54, ctx->r19) = ctx->r2;
    // 0x80801188: lw          $s2, 0x1C($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X1C);
    // 0x8080118C: lw          $s3, 0x20($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X20);
    // 0x80801190: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801194: sw          $v1, 0x194($s1)
    MEM_W(0X194, ctx->r17) = ctx->r3;
    // 0x80801198: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x8080119C: jr          $ra
    // 0x808011A0: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
    return;
    // 0x808011A0: addiu       $sp, $sp, 0x28
    ctx->r29 = ADD32(ctx->r29, 0X28);
;}
RECOMP_FUNC void getNpcMissingHealth(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x8080127C: addiu       $sp, $sp, -0x20
    ctx->r29 = ADD32(ctx->r29, -0X20);
    // 0x80801280: sw          $s0, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r16;
    // 0x80801284: sw          $ra, 0x1C($sp)
    MEM_W(0X1C, ctx->r29) = ctx->r31;
    // 0x80801288: sw          $s1, 0x18($sp)
    MEM_W(0X18, ctx->r29) = ctx->r17;
    // 0x8080128C: lbu         $v0, 0x1A7($a0)
    ctx->r2 = MEM_BU(ctx->r4, 0X1A7);
    // 0x80801290: lw          $v1, 0x190($a0)
    ctx->r3 = MEM_W(ctx->r4, 0X190);
    // 0x80801294: beq         $v0, $zero, L_808012B8
    if (ctx->r2 == 0) {
        // 0x80801298: or          $s0, $a0, $zero
        ctx->r16 = ctx->r4 | 0;
            goto L_808012B8;
    }
    // 0x80801298: or          $s0, $a0, $zero
    ctx->r16 = ctx->r4 | 0;
    // 0x8080129C: lw          $v0, 0x194($a0)
    ctx->r2 = MEM_W(ctx->r4, 0X194);
    // 0x808012A0: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x808012A4: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x808012A8: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x808012AC: subu        $v0, $v0, $v1
    ctx->r2 = SUB32(ctx->r2, ctx->r3);
    // 0x808012B0: jr          $ra
    // 0x808012B4: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    return;
    // 0x808012B4: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
L_808012B8:
    // 0x808012B8: lui         $v0, 0x8013
    ctx->r2 = S32(0X8013 << 16);
    // 0x808012BC: lw          $s1, 0x7CE4($v0)
    ctx->r17 = MEM_W(ctx->r2, 0X7CE4);
    // 0x808012C0: lui         $v0, 0xFF80
    ctx->r2 = S32(0XFF80 << 16);
    // 0x808012C4: sll         $s1, $s1, 2
    ctx->r17 = S32(ctx->r17 << 2);
    // 0x808012C8: addu        $s1, $s1, $v1
    ctx->r17 = ADD32(ctx->r17, ctx->r3);
    // 0x808012CC: and         $v0, $s1, $v0
    ctx->r2 = ctx->r17 & ctx->r2;
    // 0x808012D0: lui         $v1, 0x8000
    ctx->r3 = S32(0X8000 << 16);
    // 0x808012D4: beql        $v0, $v1, L_808012F0
    if (ctx->r2 == ctx->r3) {
        // 0x808012D8: lw          $v0, 0x194($s0)
        ctx->r2 = MEM_W(ctx->r16, 0X194);
            goto L_808012F0;
    }
    goto skip_0;
    // 0x808012D8: lw          $v0, 0x194($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X194);
    skip_0:
    // 0x808012DC: jal         0x8F000004
    // 0x808012E0: or          $a0, $s1, $zero
    ctx->r4 = ctx->r17 | 0;
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x808012E0: or          $a0, $s1, $zero
    ctx->r4 = ctx->r17 | 0;
    after_0:
    // 0x808012E4: beq         $v0, $zero, L_8080130C
    if (ctx->r2 == 0) {
        // 0x808012E8: lw          $ra, 0x1C($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X1C);
            goto L_8080130C;
    }
    // 0x808012E8: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x808012EC: lw          $v0, 0x194($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X194);
L_808012F0:
    // 0x808012F0: lw          $v1, 0x0($s1)
    ctx->r3 = MEM_W(ctx->r17, 0X0);
    // 0x808012F4: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x808012F8: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x808012FC: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801300: subu        $v0, $v0, $v1
    ctx->r2 = SUB32(ctx->r2, ctx->r3);
    // 0x80801304: jr          $ra
    // 0x80801308: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    return;
    // 0x80801308: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
L_8080130C:
    // 0x8080130C: lw          $v0, 0x194($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X194);
    // 0x80801310: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x80801314: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801318: jr          $ra
    // 0x8080131C: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    return;
    // 0x8080131C: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
;}
RECOMP_FUNC void dealDamageToNpc(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801208: lbu         $v1, 0x1A7($a0)
    ctx->r3 = MEM_BU(ctx->r4, 0X1A7);
    // 0x8080120C: beq         $v1, $zero, L_80801220
    if (ctx->r3 == 0) {
        // 0x80801210: lw          $v0, 0x190($a0)
        ctx->r2 = MEM_W(ctx->r4, 0X190);
            goto L_80801220;
    }
    // 0x80801210: lw          $v0, 0x190($a0)
    ctx->r2 = MEM_W(ctx->r4, 0X190);
    // 0x80801214: subu        $v0, $v0, $a1
    ctx->r2 = SUB32(ctx->r2, ctx->r5);
    // 0x80801218: jr          $ra
    // 0x8080121C: sw          $v0, 0x190($a0)
    MEM_W(0X190, ctx->r4) = ctx->r2;
    return;
    // 0x8080121C: sw          $v0, 0x190($a0)
    MEM_W(0X190, ctx->r4) = ctx->r2;
L_80801220:
    // 0x80801220: addiu       $sp, $sp, -0x18
    ctx->r29 = ADD32(ctx->r29, -0X18);
    // 0x80801224: lui         $v1, 0x8013
    ctx->r3 = S32(0X8013 << 16);
    // 0x80801228: sw          $s0, 0x10($sp)
    MEM_W(0X10, ctx->r29) = ctx->r16;
    // 0x8080122C: lw          $s0, 0x7CE4($v1)
    ctx->r16 = MEM_W(ctx->r3, 0X7CE4);
    // 0x80801230: lui         $v1, 0x8000
    ctx->r3 = S32(0X8000 << 16);
    // 0x80801234: sll         $s0, $s0, 2
    ctx->r16 = S32(ctx->r16 << 2);
    // 0x80801238: addu        $s0, $s0, $v0
    ctx->r16 = ADD32(ctx->r16, ctx->r2);
    // 0x8080123C: lui         $v0, 0xFF80
    ctx->r2 = S32(0XFF80 << 16);
    // 0x80801240: and         $v0, $s0, $v0
    ctx->r2 = ctx->r16 & ctx->r2;
    // 0x80801244: beq         $v0, $v1, L_80801260
    if (ctx->r2 == ctx->r3) {
        // 0x80801248: sw          $ra, 0x14($sp)
        MEM_W(0X14, ctx->r29) = ctx->r31;
            goto L_80801260;
    }
    // 0x80801248: sw          $ra, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r31;
    // 0x8080124C: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    // 0x80801250: jal         0x8F000004
    // 0x80801254: sw          $a1, 0x1C($sp)
    MEM_W(0X1C, ctx->r29) = ctx->r5;
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x80801254: sw          $a1, 0x1C($sp)
    MEM_W(0X1C, ctx->r29) = ctx->r5;
    after_0:
    // 0x80801258: beq         $v0, $zero, L_8080126C
    if (ctx->r2 == 0) {
        // 0x8080125C: lw          $a1, 0x1C($sp)
        ctx->r5 = MEM_W(ctx->r29, 0X1C);
            goto L_8080126C;
    }
    // 0x8080125C: lw          $a1, 0x1C($sp)
    ctx->r5 = MEM_W(ctx->r29, 0X1C);
L_80801260:
    // 0x80801260: lw          $v0, 0x0($s0)
    ctx->r2 = MEM_W(ctx->r16, 0X0);
    // 0x80801264: subu        $v0, $v0, $a1
    ctx->r2 = SUB32(ctx->r2, ctx->r5);
    // 0x80801268: sw          $v0, 0x0($s0)
    MEM_W(0X0, ctx->r16) = ctx->r2;
L_8080126C:
    // 0x8080126C: lw          $ra, 0x14($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X14);
    // 0x80801270: lw          $s0, 0x10($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X10);
    // 0x80801274: jr          $ra
    // 0x80801278: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
    return;
    // 0x80801278: addiu       $sp, $sp, 0x18
    ctx->r29 = ADD32(ctx->r29, 0X18);
;}
RECOMP_FUNC void getNpcHealthPercentage(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801320: addiu       $sp, $sp, -0x20
    ctx->r29 = ADD32(ctx->r29, -0X20);
    // 0x80801324: sw          $s0, 0x14($sp)
    MEM_W(0X14, ctx->r29) = ctx->r16;
    // 0x80801328: sw          $ra, 0x1C($sp)
    MEM_W(0X1C, ctx->r29) = ctx->r31;
    // 0x8080132C: sw          $s1, 0x18($sp)
    MEM_W(0X18, ctx->r29) = ctx->r17;
    // 0x80801330: lbu         $v1, 0x1A7($a0)
    ctx->r3 = MEM_BU(ctx->r4, 0X1A7);
    // 0x80801334: lw          $v0, 0x190($a0)
    ctx->r2 = MEM_W(ctx->r4, 0X190);
    // 0x80801338: beq         $v1, $zero, L_8080137C
    if (ctx->r3 == 0) {
        // 0x8080133C: or          $s0, $a0, $zero
        ctx->r16 = ctx->r4 | 0;
            goto L_8080137C;
    }
    // 0x8080133C: or          $s0, $a0, $zero
    ctx->r16 = ctx->r4 | 0;
    // 0x80801340: lw          $v1, 0x194($a0)
    ctx->r3 = MEM_W(ctx->r4, 0X194);
    // 0x80801344: mtc1        $v0, $f0
    ctx->f0.u32l = ctx->r2;
    // 0x80801348: mtc1        $v1, $f2
    ctx->f2.u32l = ctx->r3;
    // 0x8080134C: cvt.s.w     $f0, $f0
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    ctx->f0.fl = CVT_S_W(ctx->f0.u32l);
    // 0x80801350: cvt.s.w     $f2, $f2
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 2);
    ctx->f2.fl = CVT_S_W(ctx->f2.u32l);
    // 0x80801354: div.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = DIV_S(ctx->f0.fl, ctx->f2.fl);
    // 0x80801358: lui         $v0, 0x800A
    ctx->r2 = S32(0X800A << 16);
    // 0x8080135C: ori         $v0, $v0, 0x89DC
    ctx->r2 = ctx->r2 | 0X89DC;
    // 0x80801360: lwc1        $f2, 0x0($v0)
    ctx->f2.u32l = MEM_W(ctx->r2, 0X0);
    // 0x80801364: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x80801368: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x8080136C: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801370: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    // 0x80801374: jr          $ra
    // 0x80801378: mul.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = MUL_S(ctx->f0.fl, ctx->f2.fl);
    return;
    // 0x80801378: mul.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = MUL_S(ctx->f0.fl, ctx->f2.fl);
L_8080137C:
    // 0x8080137C: lui         $v1, 0x8013
    ctx->r3 = S32(0X8013 << 16);
    // 0x80801380: lw          $s1, 0x7CE4($v1)
    ctx->r17 = MEM_W(ctx->r3, 0X7CE4);
    // 0x80801384: lui         $v1, 0x8000
    ctx->r3 = S32(0X8000 << 16);
    // 0x80801388: sll         $s1, $s1, 2
    ctx->r17 = S32(ctx->r17 << 2);
    // 0x8080138C: addu        $s1, $s1, $v0
    ctx->r17 = ADD32(ctx->r17, ctx->r2);
    // 0x80801390: lui         $v0, 0xFF80
    ctx->r2 = S32(0XFF80 << 16);
    // 0x80801394: and         $v0, $s1, $v0
    ctx->r2 = ctx->r17 & ctx->r2;
    // 0x80801398: beql        $v0, $v1, L_808013B4
    if (ctx->r2 == ctx->r3) {
        // 0x8080139C: lw          $v0, 0x0($s1)
        ctx->r2 = MEM_W(ctx->r17, 0X0);
            goto L_808013B4;
    }
    goto skip_0;
    // 0x8080139C: lw          $v0, 0x0($s1)
    ctx->r2 = MEM_W(ctx->r17, 0X0);
    skip_0:
    // 0x808013A0: jal         0x8F000004
    // 0x808013A4: or          $a0, $s1, $zero
    ctx->r4 = ctx->r17 | 0;
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x808013A4: or          $a0, $s1, $zero
    ctx->r4 = ctx->r17 | 0;
    after_0:
    // 0x808013A8: beq         $v0, $zero, L_808013F0
    if (ctx->r2 == 0) {
        // 0x808013AC: lw          $ra, 0x1C($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X1C);
            goto L_808013F0;
    }
    // 0x808013AC: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x808013B0: lw          $v0, 0x0($s1)
    ctx->r2 = MEM_W(ctx->r17, 0X0);
L_808013B4:
    // 0x808013B4: lw          $v1, 0x194($s0)
    ctx->r3 = MEM_W(ctx->r16, 0X194);
    // 0x808013B8: mtc1        $v0, $f0
    ctx->f0.u32l = ctx->r2;
    // 0x808013BC: mtc1        $v1, $f2
    ctx->f2.u32l = ctx->r3;
    // 0x808013C0: cvt.s.w     $f0, $f0
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    ctx->f0.fl = CVT_S_W(ctx->f0.u32l);
    // 0x808013C4: cvt.s.w     $f2, $f2
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 2);
    ctx->f2.fl = CVT_S_W(ctx->f2.u32l);
    // 0x808013C8: div.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = DIV_S(ctx->f0.fl, ctx->f2.fl);
    // 0x808013CC: lui         $v0, 0x800A
    ctx->r2 = S32(0X800A << 16);
    // 0x808013D0: ori         $v0, $v0, 0x89D8
    ctx->r2 = ctx->r2 | 0X89D8;
    // 0x808013D4: lwc1        $f2, 0x0($v0)
    ctx->f2.u32l = MEM_W(ctx->r2, 0X0);
    // 0x808013D8: lw          $ra, 0x1C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X1C);
    // 0x808013DC: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x808013E0: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x808013E4: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    // 0x808013E8: jr          $ra
    // 0x808013EC: mul.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = MUL_S(ctx->f0.fl, ctx->f2.fl);
    return;
    // 0x808013EC: mul.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = MUL_S(ctx->f0.fl, ctx->f2.fl);
L_808013F0:
    // 0x808013F0: lw          $s1, 0x18($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X18);
    // 0x808013F4: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x808013F8: mtc1        $zero, $f0
    ctx->f0.u32l = 0;
    // 0x808013FC: jr          $ra
    // 0x80801400: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
    return;
    // 0x80801400: addiu       $sp, $sp, 0x20
    ctx->r29 = ADD32(ctx->r29, 0X20);
;}

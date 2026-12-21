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
    // 0x8080100C: lw          $t2, 0x19E8($a0)
    ctx->r10 = MEM_W(ctx->r4, 0X19E8);
    // 0x80801010: lui         $t1, 0x8080
    ctx->r9 = S32(0X8080 << 16);
    // 0x80801014: addu        $a2, $a2, $t2
    ctx->r6 = ADD32(ctx->r6, ctx->r10);
    // 0x80801018: or          $v1, $t2, $zero
    ctx->r3 = ctx->r10 | 0;
    // 0x8080101C: or          $t0, $zero, $zero
    ctx->r8 = 0 | 0;
    // 0x80801020: b           L_80801044
    // 0x80801024: addiu       $t1, $t1, 0x19EC
    ctx->r9 = ADD32(ctx->r9, 0X19EC);
        goto L_80801044;
    // 0x80801024: addiu       $t1, $t1, 0x19EC
    ctx->r9 = ADD32(ctx->r9, 0X19EC);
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
    MEM_B_STORE(-0X1, ctx->r7, ctx->r8);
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
    // 0x80801058: sw          $v1, 0x19E8($a0)
    MEM_W_STORE(0X19E8, ctx->r4, ctx->r3);
L_8080105C:
    // 0x8080105C: jr          $ra
    // 0x80801060: nop

    return;
    // 0x80801060: nop

;}
RECOMP_FUNC void rs64_patches_sanity(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x808019CC: lui         $v0, 0x5253
    ctx->r2 = S32(0X5253 << 16);
    // 0x808019D0: jr          $ra
    // 0x808019D4: addiu       $v0, $v0, 0x3634
    ctx->r2 = ADD32(ctx->r2, 0X3634);
    return;
    // 0x808019D4: addiu       $v0, $v0, 0x3634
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
    MEM_W_STORE(0X10, ctx->r29, ctx->r16);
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
        MEM_W_STORE(0X14, ctx->r29, ctx->r31);
            goto L_808011F4;
    }
    // 0x808011E0: sw          $ra, 0x14($sp)
    MEM_W_STORE(0X14, ctx->r29, ctx->r31);
    // 0x808011E4: jal         0x8F000004
    ctx->r31 = (gpr)(int32_t)0x808011ECu;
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
    // 0x8080194C: addiu       $sp, $sp, -0x30
    ctx->r29 = ADD32(ctx->r29, -0X30);
    // 0x80801950: addiu       $v0, $sp, 0x34
    ctx->r2 = ADD32(ctx->r29, 0X34);
    // 0x80801954: sw          $s0, 0x24($sp)
    MEM_W_STORE(0X24, ctx->r29, ctx->r16);
    // 0x80801958: sw          $a2, 0x38($sp)
    MEM_W_STORE(0X38, ctx->r29, ctx->r6);
    // 0x8080195C: lui         $s0, 0x8080
    ctx->r16 = S32(0X8080 << 16);
    // 0x80801960: or          $a2, $a0, $zero
    ctx->r6 = ctx->r4 | 0;
    // 0x80801964: lui         $a0, 0x8080
    ctx->r4 = S32(0X8080 << 16);
    // 0x80801968: sw          $s1, 0x28($sp)
    MEM_W_STORE(0X28, ctx->r29, ctx->r17);
    // 0x8080196C: sw          $a1, 0x34($sp)
    MEM_W_STORE(0X34, ctx->r29, ctx->r5);
    // 0x80801970: sw          $a3, 0x3C($sp)
    MEM_W_STORE(0X3C, ctx->r29, ctx->r7);
    // 0x80801974: lui         $s1, 0x8080
    ctx->r17 = S32(0X8080 << 16);
    // 0x80801978: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
    // 0x8080197C: addiu       $a1, $s0, 0x19EC
    ctx->r5 = ADD32(ctx->r16, 0X19EC);
    // 0x80801980: addiu       $a0, $a0, 0x1000
    ctx->r4 = ADD32(ctx->r4, 0X1000);
    // 0x80801984: sw          $ra, 0x2C($sp)
    MEM_W_STORE(0X2C, ctx->r29, ctx->r31);
    // 0x80801988: sw          $zero, 0x19E8($s1)
    MEM_W_STORE(0X19E8, ctx->r17, 0);
    // 0x8080198C: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x80801994u;
    // 0x80801990: sw          $v0, 0x10($sp)
    MEM_W_STORE(0X10, ctx->r29, ctx->r2);
    _Printf(rdram, ctx);
        goto after_0;
    // 0x80801990: sw          $v0, 0x10($sp)
    MEM_W_STORE(0X10, ctx->r29, ctx->r2);
    after_0:
    // 0x80801994: bltz        $v0, L_808019BC
    if (SIGNED(ctx->r2) < 0) {
        // 0x80801998: lw          $ra, 0x2C($sp)
        ctx->r31 = MEM_W(ctx->r29, 0X2C);
            goto L_808019BC;
    }
    // 0x80801998: lw          $ra, 0x2C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X2C);
    // 0x8080199C: lw          $v1, 0x19E8($s1)
    ctx->r3 = MEM_W(ctx->r17, 0X19E8);
    // 0x808019A0: addiu       $a0, $s0, 0x19EC
    ctx->r4 = ADD32(ctx->r16, 0X19EC);
    // 0x808019A4: addu        $v1, $v1, $a0
    ctx->r3 = ADD32(ctx->r3, ctx->r4);
    // 0x808019A8: sw          $v0, 0x18($sp)
    MEM_W_STORE(0X18, ctx->r29, ctx->r2);
    // 0x808019AC: jal         0x8F000000
    ctx->r31 = (gpr)(int32_t)0x808019B4u;
    // 0x808019B0: sb          $zero, 0x0($v1)
    MEM_B_STORE(0X0, ctx->r3, 0);
    rs64_host_puts(rdram, ctx);
        goto after_1;
    // 0x808019B0: sb          $zero, 0x0($v1)
    MEM_B_STORE(0X0, ctx->r3, 0);
    after_1:
    // 0x808019B4: lw          $v0, 0x18($sp)
    ctx->r2 = MEM_W(ctx->r29, 0X18);
    // 0x808019B8: lw          $ra, 0x2C($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X2C);
L_808019BC:
    // 0x808019BC: lw          $s1, 0x28($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X28);
    // 0x808019C0: lw          $s0, 0x24($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X24);
    // 0x808019C4: jr          $ra
    // 0x808019C8: addiu       $sp, $sp, 0x30
    ctx->r29 = ADD32(ctx->r29, 0X30);
    return;
    // 0x808019C8: addiu       $sp, $sp, 0x30
    ctx->r29 = ADD32(ctx->r29, 0X30);
;}
RECOMP_FUNC void initFactor5Mutex(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801064: lui         $v0, 0x8080
    ctx->r2 = S32(0X8080 << 16);
    // 0x80801068: lw          $v1, 0x19E4($v0)
    ctx->r3 = MEM_W(ctx->r2, 0X19E4);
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
    MEM_W_STORE(0X10, ctx->r29, ctx->r16);
    // 0x80801084: lui         $s0, 0x8014
    ctx->r16 = S32(0X8014 << 16);
    // 0x80801088: ori         $a1, $s0, 0x99A8
    ctx->r5 = ctx->r16 | 0X99A8;
    // 0x8080108C: addiu       $a0, $a1, -0x18
    ctx->r4 = ADD32(ctx->r5, -0X18);
    // 0x80801090: addiu       $a2, $zero, 0x1
    ctx->r6 = ADD32(0, 0X1);
    // 0x80801094: sw          $ra, 0x14($sp)
    MEM_W_STORE(0X14, ctx->r29, ctx->r31);
    // 0x80801098: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808010A0u;
    // 0x8080109C: sw          $v1, 0x19E4($v0)
    MEM_W_STORE(0X19E4, ctx->r2, ctx->r3);
    osCreateMesgQueue_recomp(rdram, ctx);
        goto after_0;
    // 0x8080109C: sw          $v1, 0x19E4($v0)
    MEM_W_STORE(0X19E4, ctx->r2, ctx->r3);
    after_0:
    // 0x808010A0: ori         $a0, $s0, 0x9990
    ctx->r4 = ctx->r16 | 0X9990;
    // 0x808010A4: or          $a2, $zero, $zero
    ctx->r6 = 0 | 0;
    // 0x808010A8: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808010B0u;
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
    MEM_W_STORE(0X14, ctx->r29, ctx->r16);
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
    MEM_W_STORE(0X20, ctx->r29, ctx->r19);
    // 0x808010E8: sw          $s2, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r18);
    // 0x808010EC: sw          $s1, 0x18($sp)
    MEM_W_STORE(0X18, ctx->r29, ctx->r17);
    // 0x808010F0: sw          $ra, 0x24($sp)
    MEM_W_STORE(0X24, ctx->r29, ctx->r31);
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
    MEM_W_STORE(0X190, ctx->r17, ctx->r18);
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
    MEM_W_STORE(0X194, ctx->r17, ctx->r3);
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
    MEM_W_STORE(0X190, ctx->r17, ctx->r2);
    // 0x80801158: sw          $v1, 0x194($s1)
    MEM_W_STORE(0X194, ctx->r17, ctx->r3);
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
    ctx->r31 = (gpr)(int32_t)0x80801170u;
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
    MEM_W_STORE(0X54, ctx->r19, ctx->r2);
    // 0x80801188: lw          $s2, 0x1C($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X1C);
    // 0x8080118C: lw          $s3, 0x20($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X20);
    // 0x80801190: lw          $s0, 0x14($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X14);
    // 0x80801194: sw          $v1, 0x194($s1)
    MEM_W_STORE(0X194, ctx->r17, ctx->r3);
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
    MEM_W_STORE(0X14, ctx->r29, ctx->r16);
    // 0x80801284: sw          $ra, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r31);
    // 0x80801288: sw          $s1, 0x18($sp)
    MEM_W_STORE(0X18, ctx->r29, ctx->r17);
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
    ctx->r31 = (gpr)(int32_t)0x808012E4u;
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
RECOMP_FUNC void emitProfilerBarSegment(uint8_t* rdram, recomp_context* ctx) {
    uint64_t hi = 0, lo = 0, result = 0;
    int c1cs = 0;
    // 0x80801404: addiu       $sp, $sp, -0x38
    ctx->r29 = ADD32(ctx->r29, -0X38);
    // 0x80801408: lui         $v0, 0x8003
    ctx->r2 = S32(0X8003 << 16);
    // 0x8080140C: ori         $v0, $v0, 0x8CE0
    ctx->r2 = ctx->r2 | 0X8CE0;
    // 0x80801410: sw          $s0, 0x10($sp)
    MEM_W_STORE(0X10, ctx->r29, ctx->r16);
    // 0x80801414: sw          $ra, 0x34($sp)
    MEM_W_STORE(0X34, ctx->r29, ctx->r31);
    // 0x80801418: sw          $fp, 0x30($sp)
    MEM_W_STORE(0X30, ctx->r29, ctx->r30);
    // 0x8080141C: sw          $s7, 0x2C($sp)
    MEM_W_STORE(0X2C, ctx->r29, ctx->r23);
    // 0x80801420: sw          $s6, 0x28($sp)
    MEM_W_STORE(0X28, ctx->r29, ctx->r22);
    // 0x80801424: sw          $s5, 0x24($sp)
    MEM_W_STORE(0X24, ctx->r29, ctx->r21);
    // 0x80801428: sw          $s4, 0x20($sp)
    MEM_W_STORE(0X20, ctx->r29, ctx->r20);
    // 0x8080142C: sw          $s3, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r19);
    // 0x80801430: sw          $s2, 0x18($sp)
    MEM_W_STORE(0X18, ctx->r29, ctx->r18);
    // 0x80801434: sw          $s1, 0x14($sp)
    MEM_W_STORE(0X14, ctx->r29, ctx->r17);
    // 0x80801438: lbu         $v1, 0x0($v0)
    ctx->r3 = MEM_BU(ctx->r2, 0X0);
    // 0x8080143C: andi        $v1, $v1, 0xFF
    ctx->r3 = ctx->r3 & 0XFF;
    // 0x80801440: bne         $v1, $zero, L_8080147C
    if (ctx->r3 != 0) {
        // 0x80801444: or          $s0, $a0, $zero
        ctx->r16 = ctx->r4 | 0;
            goto L_8080147C;
    }
    // 0x80801444: or          $s0, $a0, $zero
    ctx->r16 = ctx->r4 | 0;
    // 0x80801448: lw          $ra, 0x34($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X34);
    // 0x8080144C: lw          $fp, 0x30($sp)
    ctx->r30 = MEM_W(ctx->r29, 0X30);
    // 0x80801450: lw          $s7, 0x2C($sp)
    ctx->r23 = MEM_W(ctx->r29, 0X2C);
    // 0x80801454: lw          $s6, 0x28($sp)
    ctx->r22 = MEM_W(ctx->r29, 0X28);
    // 0x80801458: lw          $s5, 0x24($sp)
    ctx->r21 = MEM_W(ctx->r29, 0X24);
    // 0x8080145C: lw          $s4, 0x20($sp)
    ctx->r20 = MEM_W(ctx->r29, 0X20);
    // 0x80801460: lw          $s3, 0x1C($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X1C);
    // 0x80801464: lw          $s2, 0x18($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X18);
    // 0x80801468: lw          $s1, 0x14($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X14);
    // 0x8080146C: or          $v0, $s0, $zero
    ctx->r2 = ctx->r16 | 0;
    // 0x80801470: lw          $s0, 0x10($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X10);
    // 0x80801474: jr          $ra
    // 0x80801478: addiu       $sp, $sp, 0x38
    ctx->r29 = ADD32(ctx->r29, 0X38);
    return;
    // 0x80801478: addiu       $sp, $sp, 0x38
    ctx->r29 = ADD32(ctx->r29, 0X38);
L_8080147C:
    // 0x8080147C: lui         $v1, 0x3B9A
    ctx->r3 = S32(0X3B9A << 16);
    // 0x80801480: ori         $v1, $v1, 0xCA00
    ctx->r3 = ctx->r3 | 0XCA00;
    // 0x80801484: multu       $a1, $v1
    result = U64(U32(ctx->r5)) * U64(U32(ctx->r3)); lo = S32(result >> 0); hi = S32(result >> 32);
    // 0x80801488: or          $s2, $a2, $zero
    ctx->r18 = ctx->r6 | 0;
    // 0x8080148C: or          $s1, $a3, $zero
    ctx->r17 = ctx->r7 | 0;
    // 0x80801490: lw          $a3, 0x424($v0)
    ctx->r7 = MEM_W(ctx->r2, 0X424);
    // 0x80801494: lw          $a2, 0x420($v0)
    ctx->r6 = MEM_W(ctx->r2, 0X420);
    // 0x80801498: mflo        $a1
    ctx->r5 = lo;
    // 0x8080149C: mfhi        $a0
    ctx->r4 = hi;
    // 0x808014A0: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808014A8u;
    // 0x808014A4: nop

    u64DivU64(rdram, ctx);
        goto after_0;
    // 0x808014A4: nop

    after_0:
    // 0x808014A8: srl         $a0, $v1, 27
    ctx->r4 = S32(U32(ctx->r3) >> 27);
    // 0x808014AC: sll         $v0, $v0, 5
    ctx->r2 = S32(ctx->r2 << 5);
    // 0x808014B0: lui         $a3, 0x32
    ctx->r7 = S32(0X32 << 16);
    // 0x808014B4: or          $a0, $a0, $v0
    ctx->r4 = ctx->r4 | ctx->r2;
    // 0x808014B8: ori         $a3, $a3, 0xDCD5
    ctx->r7 = ctx->r7 | 0XDCD5;
    // 0x808014BC: or          $a2, $zero, $zero
    ctx->r6 = 0 | 0;
    // 0x808014C0: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808014C8u;
    // 0x808014C4: sll         $a1, $v1, 5
    ctx->r5 = S32(ctx->r3 << 5);
    u64DivU64(rdram, ctx);
        goto after_1;
    // 0x808014C4: sll         $a1, $v1, 5
    ctx->r5 = S32(ctx->r3 << 5);
    after_1:
    // 0x808014C8: or          $a0, $v1, $zero
    ctx->r4 = ctx->r3 | 0;
    // 0x808014CC: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x808014D0: ori         $v1, $v1, 0xA90E
    ctx->r3 = ctx->r3 | 0XA90E;
    // 0x808014D4: lhu         $v0, 0x0($v1)
    ctx->r2 = MEM_HU(ctx->r3, 0X0);
    // 0x808014D8: lhu         $s7, 0x2($v1)
    ctx->r23 = MEM_HU(ctx->r3, 0X2);
    // 0x808014DC: andi        $v0, $v0, 0xFFFF
    ctx->r2 = ctx->r2 & 0XFFFF;
    // 0x808014E0: addiu       $v0, $v0, 0x1
    ctx->r2 = ADD32(ctx->r2, 0X1);
    // 0x808014E4: sll         $s3, $v0, 2
    ctx->r19 = S32(ctx->r2 << 2);
    // 0x808014E8: addu        $s3, $s3, $v0
    ctx->r19 = ADD32(ctx->r19, ctx->r2);
    // 0x808014EC: sll         $s4, $s3, 5
    ctx->r20 = S32(ctx->r19 << 5);
    // 0x808014F0: addu        $s4, $s4, $v0
    ctx->r20 = ADD32(ctx->r20, ctx->r2);
    // 0x808014F4: srl         $s5, $s3, 4
    ctx->r21 = S32(U32(ctx->r19) >> 4);
    // 0x808014F8: srl         $s4, $s4, 9
    ctx->r20 = S32(U32(ctx->r20) >> 9);
    // 0x808014FC: srl         $s3, $s3, 3
    ctx->r19 = S32(U32(ctx->r19) >> 3);
    // 0x80801500: sltiu       $v1, $a0, 0x141
    ctx->r3 = ctx->r4 < 0X141 ? 1 : 0;
    // 0x80801504: andi        $s7, $s7, 0xFFFF
    ctx->r23 = ctx->r23 & 0XFFFF;
    // 0x80801508: addiu       $s5, $s5, 0x2
    ctx->r21 = ADD32(ctx->r21, 0X2);
    // 0x8080150C: addiu       $s4, $s4, 0x2
    ctx->r20 = ADD32(ctx->r20, 0X2);
    // 0x80801510: bne         $v1, $zero, L_8080151C
    if (ctx->r3 != 0) {
        // 0x80801514: addiu       $s3, $s3, 0x2
        ctx->r19 = ADD32(ctx->r19, 0X2);
            goto L_8080151C;
    }
    // 0x80801514: addiu       $s3, $s3, 0x2
    ctx->r19 = ADD32(ctx->r19, 0X2);
    // 0x80801518: addiu       $a0, $zero, 0x140
    ctx->r4 = ADD32(0, 0X140);
L_8080151C:
    // 0x8080151C: mtc1        $v0, $f0
    ctx->f0.u32l = ctx->r2;
    // 0x80801520: lui         $v1, 0x8080
    ctx->r3 = S32(0X8080 << 16);
    // 0x80801524: cvt.s.w     $f2, $f0
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 0);
    ctx->f2.fl = CVT_S_W(ctx->f0.u32l);
    // 0x80801528: lwc1        $f0, 0x19D8($v1)
    ctx->f0.u32l = MEM_W(ctx->r3, 0X19D8);
    // 0x8080152C: subu        $s2, $s7, $s2
    ctx->r18 = SUB32(ctx->r23, ctx->r18);
    // 0x80801530: div.s       $f0, $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f0.fl = DIV_S(ctx->f0.fl, ctx->f2.fl);
    // 0x80801534: mtc1        $s2, $f2
    ctx->f2.u32l = ctx->r18;
    // 0x80801538: lui         $v1, 0x8080
    ctx->r3 = S32(0X8080 << 16);
    // 0x8080153C: cvt.s.w     $f4, $f2
    CHECK_FR(ctx, 4);
    CHECK_FR(ctx, 2);
    ctx->f4.fl = CVT_S_W(ctx->f2.u32l);
    // 0x80801540: lwc1        $f2, 0x19DC($v1)
    ctx->f2.u32l = MEM_W(ctx->r3, 0X19DC);
    // 0x80801544: mul.s       $f2, $f0, $f2
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    NAN_CHECK(ctx->f0.fl); NAN_CHECK(ctx->f2.fl); 
    ctx->f2.fl = MUL_S(ctx->f0.fl, ctx->f2.fl);
    // 0x80801548: mult        $a0, $v0
    result = S64(S32(ctx->r4)) * S64(S32(ctx->r2)); lo = S32(result >> 0); hi = S32(result >> 32);
    // 0x8080154C: lui         $v0, 0x8080
    ctx->r2 = S32(0X8080 << 16);
    // 0x80801550: mul.s       $f0, $f4, $f0
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 4);
    CHECK_FR(ctx, 0);
    NAN_CHECK(ctx->f4.fl); NAN_CHECK(ctx->f0.fl); 
    ctx->f0.fl = MUL_S(ctx->f4.fl, ctx->f0.fl);
    // 0x80801554: lwc1        $f4, 0x19E0($v0)
    ctx->f4.u32l = MEM_W(ctx->r2, 0X19E0);
    // 0x80801558: add.s       $f2, $f2, $f4
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 2);
    CHECK_FR(ctx, 4);
    NAN_CHECK(ctx->f2.fl); NAN_CHECK(ctx->f4.fl); 
    ctx->f2.fl = ctx->f2.fl + ctx->f4.fl;
    // 0x8080155C: trunc.w.s   $f0, $f0
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 0);
    ctx->f0.u32l = TRUNC_W_S(ctx->f0.fl);
    // 0x80801560: mfc1        $s2, $f0
    ctx->r18 = (int32_t)ctx->f0.u32l;
    // 0x80801564: trunc.w.s   $f0, $f2
    CHECK_FR(ctx, 0);
    CHECK_FR(ctx, 2);
    ctx->f0.u32l = TRUNC_W_S(ctx->f2.fl);
    // 0x80801568: mflo        $s6
    ctx->r22 = lo;
    // 0x8080156C: mfc1        $v0, $f0
    ctx->r2 = (int32_t)ctx->f0.u32l;
    // 0x80801570: srl         $s6, $s6, 9
    ctx->r22 = S32(U32(ctx->r22) >> 9);
    // 0x80801574: addiu       $s6, $s6, 0x2
    ctx->r22 = ADD32(ctx->r22, 0X2);
    // 0x80801578: bgtz        $v0, L_80801584
    if (SIGNED(ctx->r2) > 0) {
        // 0x8080157C: subu        $s7, $s7, $s2
        ctx->r23 = SUB32(ctx->r23, ctx->r18);
            goto L_80801584;
    }
    // 0x8080157C: subu        $s7, $s7, $s2
    ctx->r23 = SUB32(ctx->r23, ctx->r18);
    // 0x80801580: addiu       $v0, $zero, 0x1
    ctx->r2 = ADD32(0, 0X1);
L_80801584:
    // 0x80801584: lw          $a1, 0x4C($sp)
    ctx->r5 = MEM_W(ctx->r29, 0X4C);
    // 0x80801588: lw          $a0, 0x48($sp)
    ctx->r4 = MEM_W(ctx->r29, 0X48);
    // 0x8080158C: sll         $s1, $s1, 8
    ctx->r17 = S32(ctx->r17 << 8);
    // 0x80801590: sra         $a1, $a1, 2
    ctx->r5 = S32(SIGNED(ctx->r5) >> 2);
    // 0x80801594: lui         $fp, 0x8011
    ctx->r30 = S32(0X8011 << 16);
    // 0x80801598: lw          $v1, 0x63D4($fp)
    ctx->r3 = MEM_W(ctx->r30, 0X63D4);
    // 0x8080159C: andi        $s1, $s1, 0xF800
    ctx->r17 = ctx->r17 & 0XF800;
    // 0x808015A0: andi        $a1, $a1, 0x3E
    ctx->r5 = ctx->r5 & 0X3E;
    // 0x808015A4: sll         $a0, $a0, 3
    ctx->r4 = S32(ctx->r4 << 3);
    // 0x808015A8: andi        $a0, $a0, 0x7C0
    ctx->r4 = ctx->r4 & 0X7C0;
    // 0x808015AC: or          $s1, $s1, $a1
    ctx->r17 = ctx->r17 | ctx->r5;
    // 0x808015B0: or          $s1, $s1, $a0
    ctx->r17 = ctx->r17 | ctx->r4;
    // 0x808015B4: sltu        $a0, $s0, $v1
    ctx->r4 = ctx->r16 < ctx->r3 ? 1 : 0;
    // 0x808015B8: addu        $s2, $v0, $s7
    ctx->r18 = ADD32(ctx->r2, ctx->r23);
    // 0x808015BC: beq         $a0, $zero, L_8080178C
    if (ctx->r4 == 0) {
        // 0x808015C0: ori         $s1, $s1, 0x1
        ctx->r17 = ctx->r17 | 0X1;
            goto L_8080178C;
    }
    // 0x808015C0: ori         $s1, $s1, 0x1
    ctx->r17 = ctx->r17 | 0X1;
    // 0x808015C4: addiu       $a1, $s0, 0x8
    ctx->r5 = ADD32(ctx->r16, 0X8);
    // 0x808015C8: lui         $a0, 0xE700
    ctx->r4 = S32(0XE700 << 16);
    // 0x808015CC: sltu        $v0, $a1, $v1
    ctx->r2 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x808015D0: sw          $a0, 0x0($s0)
    MEM_W_STORE(0X0, ctx->r16, ctx->r4);
    // 0x808015D4: beq         $v0, $zero, L_808017C0
    if (ctx->r2 == 0) {
        // 0x808015D8: sw          $zero, 0x4($s0)
        MEM_W_STORE(0X4, ctx->r16, 0);
            goto L_808017C0;
    }
    // 0x808015D8: sw          $zero, 0x4($s0)
    MEM_W_STORE(0X4, ctx->r16, 0);
L_808015DC:
    // 0x808015DC: lui         $a0, 0xB900
    ctx->r4 = S32(0XB900 << 16);
    // 0x808015E0: addiu       $a0, $a0, 0x31D
    ctx->r4 = ADD32(ctx->r4, 0X31D);
    // 0x808015E4: addiu       $v0, $a1, 0x8
    ctx->r2 = ADD32(ctx->r5, 0X8);
    // 0x808015E8: sw          $a0, 0x0($a1)
    MEM_W_STORE(0X0, ctx->r5, ctx->r4);
    // 0x808015EC: lui         $a0, 0xF0A
    ctx->r4 = S32(0XF0A << 16);
    // 0x808015F0: addiu       $a0, $a0, 0x4000
    ctx->r4 = ADD32(ctx->r4, 0X4000);
    // 0x808015F4: sltu        $a2, $v0, $v1
    ctx->r6 = ctx->r2 < ctx->r3 ? 1 : 0;
    // 0x808015F8: beq         $a2, $zero, L_80801804
    if (ctx->r6 == 0) {
        // 0x808015FC: sw          $a0, 0x4($a1)
        MEM_W_STORE(0X4, ctx->r5, ctx->r4);
            goto L_80801804;
    }
    // 0x808015FC: sw          $a0, 0x4($a1)
    MEM_W_STORE(0X4, ctx->r5, ctx->r4);
L_80801600:
    // 0x80801600: lui         $a0, 0xBA00
    ctx->r4 = S32(0XBA00 << 16);
    // 0x80801604: addiu       $a0, $a0, 0x1402
    ctx->r4 = ADD32(ctx->r4, 0X1402);
    // 0x80801608: addiu       $a1, $v0, 0x8
    ctx->r5 = ADD32(ctx->r2, 0X8);
    // 0x8080160C: sw          $a0, 0x0($v0)
    MEM_W_STORE(0X0, ctx->r2, ctx->r4);
    // 0x80801610: sltu        $a2, $a1, $v1
    ctx->r6 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x80801614: lui         $a0, 0x30
    ctx->r4 = S32(0X30 << 16);
    // 0x80801618: beq         $a2, $zero, L_80801840
    if (ctx->r6 == 0) {
        // 0x8080161C: sw          $a0, 0x4($v0)
        MEM_W_STORE(0X4, ctx->r2, ctx->r4);
            goto L_80801840;
    }
    // 0x8080161C: sw          $a0, 0x4($v0)
    MEM_W_STORE(0X4, ctx->r2, ctx->r4);
L_80801620:
    // 0x80801620: lui         $a2, 0xFF
    ctx->r6 = S32(0XFF << 16);
    // 0x80801624: sll         $s2, $s2, 2
    ctx->r18 = S32(ctx->r18 << 2);
    // 0x80801628: ori         $a2, $a2, 0xC000
    ctx->r6 = ctx->r6 | 0XC000;
    // 0x8080162C: sll         $s5, $s5, 14
    ctx->r21 = S32(ctx->r21 << 14);
    // 0x80801630: andi        $fp, $s2, 0xFFC
    ctx->r30 = ctx->r18 & 0XFFC;
    // 0x80801634: and         $s5, $s5, $a2
    ctx->r21 = ctx->r21 & ctx->r6;
    // 0x80801638: lui         $a0, 0xF700
    ctx->r4 = S32(0XF700 << 16);
    // 0x8080163C: addiu       $a3, $a1, 0x8
    ctx->r7 = ADD32(ctx->r5, 0X8);
    // 0x80801640: sll         $s0, $s7, 2
    ctx->r16 = S32(ctx->r23 << 2);
    // 0x80801644: lui         $a2, 0x4211
    ctx->r6 = S32(0X4211 << 16);
    // 0x80801648: or          $s5, $s5, $fp
    ctx->r21 = ctx->r21 | ctx->r30;
    // 0x8080164C: andi        $s0, $s0, 0xFFC
    ctx->r16 = ctx->r16 & 0XFFC;
    // 0x80801650: sw          $a0, 0x0($a1)
    MEM_W_STORE(0X0, ctx->r5, ctx->r4);
    // 0x80801654: addiu       $a2, $a2, 0x4211
    ctx->r6 = ADD32(ctx->r6, 0X4211);
    // 0x80801658: lui         $a0, 0xF600
    ctx->r4 = S32(0XF600 << 16);
    // 0x8080165C: sltu        $v0, $a3, $v1
    ctx->r2 = ctx->r7 < ctx->r3 ? 1 : 0;
    // 0x80801660: sw          $a2, 0x4($a1)
    MEM_W_STORE(0X4, ctx->r5, ctx->r6);
    // 0x80801664: or          $s5, $s5, $a0
    ctx->r21 = ctx->r21 | ctx->r4;
    // 0x80801668: beq         $v0, $zero, L_80801928
    if (ctx->r2 == 0) {
        // 0x8080166C: ori         $s2, $s0, 0x8000
        ctx->r18 = ctx->r16 | 0X8000;
            goto L_80801928;
    }
    // 0x8080166C: ori         $s2, $s0, 0x8000
    ctx->r18 = ctx->r16 | 0X8000;
L_80801670:
    // 0x80801670: addiu       $v0, $a3, 0x8
    ctx->r2 = ADD32(ctx->r7, 0X8);
    // 0x80801674: sltu        $a0, $v0, $v1
    ctx->r4 = ctx->r2 < ctx->r3 ? 1 : 0;
    // 0x80801678: sw          $s5, 0x0($a3)
    MEM_W_STORE(0X0, ctx->r7, ctx->r21);
    // 0x8080167C: beq         $a0, $zero, L_80801908
    if (ctx->r4 == 0) {
        // 0x80801680: sw          $s2, 0x4($a3)
        MEM_W_STORE(0X4, ctx->r7, ctx->r18);
            goto L_80801908;
    }
    // 0x80801680: sw          $s2, 0x4($a3)
    MEM_W_STORE(0X4, ctx->r7, ctx->r18);
L_80801684:
    // 0x80801684: addiu       $a3, $v0, 0x8
    ctx->r7 = ADD32(ctx->r2, 0X8);
    // 0x80801688: lui         $a1, 0xE700
    ctx->r5 = S32(0XE700 << 16);
    // 0x8080168C: sltu        $a0, $a3, $v1
    ctx->r4 = ctx->r7 < ctx->r3 ? 1 : 0;
    // 0x80801690: sw          $a1, 0x0($v0)
    MEM_W_STORE(0X0, ctx->r2, ctx->r5);
    // 0x80801694: beq         $a0, $zero, L_808018E4
    if (ctx->r4 == 0) {
        // 0x80801698: sw          $zero, 0x4($v0)
        MEM_W_STORE(0X4, ctx->r2, 0);
            goto L_808018E4;
    }
    // 0x80801698: sw          $zero, 0x4($v0)
    MEM_W_STORE(0X4, ctx->r2, 0);
L_8080169C:
    // 0x8080169C: lui         $a2, 0xFF
    ctx->r6 = S32(0XFF << 16);
    // 0x808016A0: ori         $a2, $a2, 0xC000
    ctx->r6 = ctx->r6 | 0XC000;
    // 0x808016A4: sll         $s3, $s3, 14
    ctx->r19 = S32(ctx->r19 << 14);
    // 0x808016A8: sll         $s4, $s4, 14
    ctx->r20 = S32(ctx->r20 << 14);
    // 0x808016AC: and         $s3, $s3, $a2
    ctx->r19 = ctx->r19 & ctx->r6;
    // 0x808016B0: and         $s4, $s4, $a2
    ctx->r20 = ctx->r20 & ctx->r6;
    // 0x808016B4: lui         $a0, 0xF700
    ctx->r4 = S32(0XF700 << 16);
    // 0x808016B8: addiu       $a1, $a3, 0x8
    ctx->r5 = ADD32(ctx->r7, 0X8);
    // 0x808016BC: lui         $a2, 0x2109
    ctx->r6 = S32(0X2109 << 16);
    // 0x808016C0: or          $s3, $s3, $fp
    ctx->r19 = ctx->r19 | ctx->r30;
    // 0x808016C4: sw          $a0, 0x0($a3)
    MEM_W_STORE(0X0, ctx->r7, ctx->r4);
    // 0x808016C8: addiu       $a2, $a2, 0x2109
    ctx->r6 = ADD32(ctx->r6, 0X2109);
    // 0x808016CC: lui         $a0, 0xF600
    ctx->r4 = S32(0XF600 << 16);
    // 0x808016D0: sltu        $v0, $a1, $v1
    ctx->r2 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x808016D4: sw          $a2, 0x4($a3)
    MEM_W_STORE(0X4, ctx->r7, ctx->r6);
    // 0x808016D8: or          $s3, $s3, $a0
    ctx->r19 = ctx->r19 | ctx->r4;
    // 0x808016DC: beq         $v0, $zero, L_808018C0
    if (ctx->r2 == 0) {
        // 0x808016E0: or          $s4, $s4, $s0
        ctx->r20 = ctx->r20 | ctx->r16;
            goto L_808018C0;
    }
    // 0x808016E0: or          $s4, $s4, $s0
    ctx->r20 = ctx->r20 | ctx->r16;
L_808016E4:
    // 0x808016E4: addiu       $v0, $a1, 0x8
    ctx->r2 = ADD32(ctx->r5, 0X8);
    // 0x808016E8: sltu        $a0, $v0, $v1
    ctx->r4 = ctx->r2 < ctx->r3 ? 1 : 0;
    // 0x808016EC: sw          $s3, 0x0($a1)
    MEM_W_STORE(0X0, ctx->r5, ctx->r19);
    // 0x808016F0: beq         $a0, $zero, L_808018A0
    if (ctx->r4 == 0) {
        // 0x808016F4: sw          $s4, 0x4($a1)
        MEM_W_STORE(0X4, ctx->r5, ctx->r20);
            goto L_808018A0;
    }
    // 0x808016F4: sw          $s4, 0x4($a1)
    MEM_W_STORE(0X4, ctx->r5, ctx->r20);
L_808016F8:
    // 0x808016F8: addiu       $a1, $v0, 0x8
    ctx->r5 = ADD32(ctx->r2, 0X8);
    // 0x808016FC: sll         $s0, $s1, 16
    ctx->r16 = S32(ctx->r17 << 16);
    // 0x80801700: lui         $a2, 0xE700
    ctx->r6 = S32(0XE700 << 16);
    // 0x80801704: sltu        $a0, $a1, $v1
    ctx->r4 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x80801708: sw          $a2, 0x0($v0)
    MEM_W_STORE(0X0, ctx->r2, ctx->r6);
    // 0x8080170C: sw          $zero, 0x4($v0)
    MEM_W_STORE(0X4, ctx->r2, 0);
    // 0x80801710: beq         $a0, $zero, L_8080187C
    if (ctx->r4 == 0) {
        // 0x80801714: addu        $s0, $s0, $s1
        ctx->r16 = ADD32(ctx->r16, ctx->r17);
            goto L_8080187C;
    }
    // 0x80801714: addu        $s0, $s0, $s1
    ctx->r16 = ADD32(ctx->r16, ctx->r17);
L_80801718:
    // 0x80801718: lui         $v0, 0xFF
    ctx->r2 = S32(0XFF << 16);
    // 0x8080171C: ori         $v0, $v0, 0xC000
    ctx->r2 = ctx->r2 | 0XC000;
    // 0x80801720: sll         $s6, $s6, 14
    ctx->r22 = S32(ctx->r22 << 14);
    // 0x80801724: and         $s6, $s6, $v0
    ctx->r22 = ctx->r22 & ctx->r2;
    // 0x80801728: addiu       $a0, $a1, 0x8
    ctx->r4 = ADD32(ctx->r5, 0X8);
    // 0x8080172C: lui         $v0, 0xF700
    ctx->r2 = S32(0XF700 << 16);
    // 0x80801730: or          $s6, $s6, $fp
    ctx->r22 = ctx->r22 | ctx->r30;
    // 0x80801734: sw          $v0, 0x0($a1)
    MEM_W_STORE(0X0, ctx->r5, ctx->r2);
    // 0x80801738: sltu        $v1, $a0, $v1
    ctx->r3 = ctx->r4 < ctx->r3 ? 1 : 0;
    // 0x8080173C: lui         $v0, 0xF600
    ctx->r2 = S32(0XF600 << 16);
    // 0x80801740: sw          $s0, 0x4($a1)
    MEM_W_STORE(0X4, ctx->r5, ctx->r16);
    // 0x80801744: beq         $v1, $zero, L_80801864
    if (ctx->r3 == 0) {
        // 0x80801748: or          $s6, $s6, $v0
        ctx->r22 = ctx->r22 | ctx->r2;
            goto L_80801864;
    }
    // 0x80801748: or          $s6, $s6, $v0
    ctx->r22 = ctx->r22 | ctx->r2;
L_8080174C:
    // 0x8080174C: lw          $ra, 0x34($sp)
    ctx->r31 = MEM_W(ctx->r29, 0X34);
    // 0x80801750: addiu       $s0, $a0, 0x8
    ctx->r16 = ADD32(ctx->r4, 0X8);
    // 0x80801754: lw          $fp, 0x30($sp)
    ctx->r30 = MEM_W(ctx->r29, 0X30);
    // 0x80801758: lw          $s7, 0x2C($sp)
    ctx->r23 = MEM_W(ctx->r29, 0X2C);
    // 0x8080175C: lw          $s5, 0x24($sp)
    ctx->r21 = MEM_W(ctx->r29, 0X24);
    // 0x80801760: lw          $s4, 0x20($sp)
    ctx->r20 = MEM_W(ctx->r29, 0X20);
    // 0x80801764: lw          $s3, 0x1C($sp)
    ctx->r19 = MEM_W(ctx->r29, 0X1C);
    // 0x80801768: lw          $s1, 0x14($sp)
    ctx->r17 = MEM_W(ctx->r29, 0X14);
    // 0x8080176C: sw          $s6, 0x0($a0)
    MEM_W_STORE(0X0, ctx->r4, ctx->r22);
    // 0x80801770: sw          $s2, 0x4($a0)
    MEM_W_STORE(0X4, ctx->r4, ctx->r18);
    // 0x80801774: lw          $s6, 0x28($sp)
    ctx->r22 = MEM_W(ctx->r29, 0X28);
    // 0x80801778: lw          $s2, 0x18($sp)
    ctx->r18 = MEM_W(ctx->r29, 0X18);
    // 0x8080177C: or          $v0, $s0, $zero
    ctx->r2 = ctx->r16 | 0;
    // 0x80801780: lw          $s0, 0x10($sp)
    ctx->r16 = MEM_W(ctx->r29, 0X10);
    // 0x80801784: jr          $ra
    // 0x80801788: addiu       $sp, $sp, 0x38
    ctx->r29 = ADD32(ctx->r29, 0X38);
    return;
    // 0x80801788: addiu       $sp, $sp, 0x38
    ctx->r29 = ADD32(ctx->r29, 0X38);
L_8080178C:
    // 0x8080178C: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x80801790: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    // 0x80801794: sw          $v0, 0x0($s0)
    MEM_W_STORE(0X0, ctx->r16, ctx->r2);
    // 0x80801798: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808017A0u;
    // 0x8080179C: sw          $zero, 0x4($s0)
    MEM_W_STORE(0X4, ctx->r16, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_2;
    // 0x8080179C: sw          $zero, 0x4($s0)
    MEM_W_STORE(0X4, ctx->r16, 0);
    after_2:
    // 0x808017A0: or          $s0, $v0, $zero
    ctx->r16 = ctx->r2 | 0;
    // 0x808017A4: lw          $v1, 0x63D4($fp)
    ctx->r3 = MEM_W(ctx->r30, 0X63D4);
    // 0x808017A8: addiu       $a1, $s0, 0x8
    ctx->r5 = ADD32(ctx->r16, 0X8);
    // 0x808017AC: lui         $a0, 0xE700
    ctx->r4 = S32(0XE700 << 16);
    // 0x808017B0: sltu        $v0, $a1, $v1
    ctx->r2 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x808017B4: sw          $a0, 0x0($s0)
    MEM_W_STORE(0X0, ctx->r16, ctx->r4);
    // 0x808017B8: bne         $v0, $zero, L_808015DC
    if (ctx->r2 != 0) {
        // 0x808017BC: sw          $zero, 0x4($s0)
        MEM_W_STORE(0X4, ctx->r16, 0);
            goto L_808015DC;
    }
    // 0x808017BC: sw          $zero, 0x4($s0)
    MEM_W_STORE(0X4, ctx->r16, 0);
L_808017C0:
    // 0x808017C0: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x808017C4: or          $a0, $a1, $zero
    ctx->r4 = ctx->r5 | 0;
    // 0x808017C8: sw          $v0, 0x8($s0)
    MEM_W_STORE(0X8, ctx->r16, ctx->r2);
    // 0x808017CC: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808017D4u;
    // 0x808017D0: sw          $zero, 0xC($s0)
    MEM_W_STORE(0XC, ctx->r16, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_3;
    // 0x808017D0: sw          $zero, 0xC($s0)
    MEM_W_STORE(0XC, ctx->r16, 0);
    after_3:
    // 0x808017D4: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x808017D8: lui         $a0, 0xB900
    ctx->r4 = S32(0XB900 << 16);
    // 0x808017DC: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x808017E0: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
    // 0x808017E4: addiu       $a0, $a0, 0x31D
    ctx->r4 = ADD32(ctx->r4, 0X31D);
    // 0x808017E8: addiu       $v0, $a1, 0x8
    ctx->r2 = ADD32(ctx->r5, 0X8);
    // 0x808017EC: sw          $a0, 0x0($a1)
    MEM_W_STORE(0X0, ctx->r5, ctx->r4);
    // 0x808017F0: lui         $a0, 0xF0A
    ctx->r4 = S32(0XF0A << 16);
    // 0x808017F4: addiu       $a0, $a0, 0x4000
    ctx->r4 = ADD32(ctx->r4, 0X4000);
    // 0x808017F8: sltu        $a2, $v0, $v1
    ctx->r6 = ctx->r2 < ctx->r3 ? 1 : 0;
    // 0x808017FC: bne         $a2, $zero, L_80801600
    if (ctx->r6 != 0) {
        // 0x80801800: sw          $a0, 0x4($a1)
        MEM_W_STORE(0X4, ctx->r5, ctx->r4);
            goto L_80801600;
    }
    // 0x80801800: sw          $a0, 0x4($a1)
    MEM_W_STORE(0X4, ctx->r5, ctx->r4);
L_80801804:
    // 0x80801804: or          $a0, $v0, $zero
    ctx->r4 = ctx->r2 | 0;
    // 0x80801808: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x8080180C: sw          $v0, 0x8($a1)
    MEM_W_STORE(0X8, ctx->r5, ctx->r2);
    // 0x80801810: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x80801818u;
    // 0x80801814: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_4;
    // 0x80801814: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    after_4:
    // 0x80801818: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x8080181C: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x80801820: lui         $a0, 0xBA00
    ctx->r4 = S32(0XBA00 << 16);
    // 0x80801824: addiu       $a0, $a0, 0x1402
    ctx->r4 = ADD32(ctx->r4, 0X1402);
    // 0x80801828: addiu       $a1, $v0, 0x8
    ctx->r5 = ADD32(ctx->r2, 0X8);
    // 0x8080182C: sw          $a0, 0x0($v0)
    MEM_W_STORE(0X0, ctx->r2, ctx->r4);
    // 0x80801830: sltu        $a2, $a1, $v1
    ctx->r6 = ctx->r5 < ctx->r3 ? 1 : 0;
    // 0x80801834: lui         $a0, 0x30
    ctx->r4 = S32(0X30 << 16);
    // 0x80801838: bne         $a2, $zero, L_80801620
    if (ctx->r6 != 0) {
        // 0x8080183C: sw          $a0, 0x4($v0)
        MEM_W_STORE(0X4, ctx->r2, ctx->r4);
            goto L_80801620;
    }
    // 0x8080183C: sw          $a0, 0x4($v0)
    MEM_W_STORE(0X4, ctx->r2, ctx->r4);
L_80801840:
    // 0x80801840: lui         $v1, 0xB500
    ctx->r3 = S32(0XB500 << 16);
    // 0x80801844: or          $a0, $a1, $zero
    ctx->r4 = ctx->r5 | 0;
    // 0x80801848: sw          $v1, 0x8($v0)
    MEM_W_STORE(0X8, ctx->r2, ctx->r3);
    // 0x8080184C: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x80801854u;
    // 0x80801850: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_5;
    // 0x80801850: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    after_5:
    // 0x80801854: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x80801858: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x8080185C: b           L_80801620
    // 0x80801860: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
        goto L_80801620;
    // 0x80801860: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
L_80801864:
    // 0x80801864: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x80801868: sw          $v0, 0x8($a1)
    MEM_W_STORE(0X8, ctx->r5, ctx->r2);
    // 0x8080186C: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x80801874u;
    // 0x80801870: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_6;
    // 0x80801870: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    after_6:
    // 0x80801874: b           L_8080174C
    // 0x80801878: or          $a0, $v0, $zero
    ctx->r4 = ctx->r2 | 0;
        goto L_8080174C;
    // 0x80801878: or          $a0, $v0, $zero
    ctx->r4 = ctx->r2 | 0;
L_8080187C:
    // 0x8080187C: lui         $v1, 0xB500
    ctx->r3 = S32(0XB500 << 16);
    // 0x80801880: or          $a0, $a1, $zero
    ctx->r4 = ctx->r5 | 0;
    // 0x80801884: sw          $v1, 0x8($v0)
    MEM_W_STORE(0X8, ctx->r2, ctx->r3);
    // 0x80801888: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x80801890u;
    // 0x8080188C: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_7;
    // 0x8080188C: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    after_7:
    // 0x80801890: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x80801894: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x80801898: b           L_80801718
    // 0x8080189C: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
        goto L_80801718;
    // 0x8080189C: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
L_808018A0:
    // 0x808018A0: or          $a0, $v0, $zero
    ctx->r4 = ctx->r2 | 0;
    // 0x808018A4: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x808018A8: sw          $v0, 0x8($a1)
    MEM_W_STORE(0X8, ctx->r5, ctx->r2);
    // 0x808018AC: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808018B4u;
    // 0x808018B0: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_8;
    // 0x808018B0: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    after_8:
    // 0x808018B4: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x808018B8: b           L_808016F8
    // 0x808018BC: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
        goto L_808016F8;
    // 0x808018BC: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
L_808018C0:
    // 0x808018C0: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x808018C4: or          $a0, $a1, $zero
    ctx->r4 = ctx->r5 | 0;
    // 0x808018C8: sw          $v0, 0x8($a3)
    MEM_W_STORE(0X8, ctx->r7, ctx->r2);
    // 0x808018CC: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808018D4u;
    // 0x808018D0: sw          $zero, 0xC($a3)
    MEM_W_STORE(0XC, ctx->r7, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_9;
    // 0x808018D0: sw          $zero, 0xC($a3)
    MEM_W_STORE(0XC, ctx->r7, 0);
    after_9:
    // 0x808018D4: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x808018D8: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x808018DC: b           L_808016E4
    // 0x808018E0: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
        goto L_808016E4;
    // 0x808018E0: or          $a1, $v0, $zero
    ctx->r5 = ctx->r2 | 0;
L_808018E4:
    // 0x808018E4: lui         $v1, 0xB500
    ctx->r3 = S32(0XB500 << 16);
    // 0x808018E8: or          $a0, $a3, $zero
    ctx->r4 = ctx->r7 | 0;
    // 0x808018EC: sw          $v1, 0x8($v0)
    MEM_W_STORE(0X8, ctx->r2, ctx->r3);
    // 0x808018F0: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x808018F8u;
    // 0x808018F4: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_10;
    // 0x808018F4: sw          $zero, 0xC($v0)
    MEM_W_STORE(0XC, ctx->r2, 0);
    after_10:
    // 0x808018F8: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x808018FC: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x80801900: b           L_8080169C
    // 0x80801904: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
        goto L_8080169C;
    // 0x80801904: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
L_80801908:
    // 0x80801908: or          $a0, $v0, $zero
    ctx->r4 = ctx->r2 | 0;
    // 0x8080190C: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x80801910: sw          $v0, 0x8($a3)
    MEM_W_STORE(0X8, ctx->r7, ctx->r2);
    // 0x80801914: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x8080191Cu;
    // 0x80801918: sw          $zero, 0xC($a3)
    MEM_W_STORE(0XC, ctx->r7, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_11;
    // 0x80801918: sw          $zero, 0xC($a3)
    MEM_W_STORE(0XC, ctx->r7, 0);
    after_11:
    // 0x8080191C: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x80801920: b           L_80801684
    // 0x80801924: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
        goto L_80801684;
    // 0x80801924: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
L_80801928:
    // 0x80801928: lui         $v0, 0xB500
    ctx->r2 = S32(0XB500 << 16);
    // 0x8080192C: or          $a0, $a3, $zero
    ctx->r4 = ctx->r7 | 0;
    // 0x80801930: sw          $v0, 0x8($a1)
    MEM_W_STORE(0X8, ctx->r5, ctx->r2);
    // 0x80801934: jal         0x80000000
    ctx->r31 = (gpr)(int32_t)0x8080193Cu;
    // 0x80801938: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    allocateDisplayListBuffer(rdram, ctx);
        goto after_12;
    // 0x80801938: sw          $zero, 0xC($a1)
    MEM_W_STORE(0XC, ctx->r5, 0);
    after_12:
    // 0x8080193C: lui         $v1, 0x8011
    ctx->r3 = S32(0X8011 << 16);
    // 0x80801940: lw          $v1, 0x63D4($v1)
    ctx->r3 = MEM_W(ctx->r3, 0X63D4);
    // 0x80801944: b           L_80801670
    // 0x80801948: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
        goto L_80801670;
    // 0x80801948: or          $a3, $v0, $zero
    ctx->r7 = ctx->r2 | 0;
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
    MEM_W_STORE(0X190, ctx->r4, ctx->r2);
    return;
    // 0x8080121C: sw          $v0, 0x190($a0)
    MEM_W_STORE(0X190, ctx->r4, ctx->r2);
L_80801220:
    // 0x80801220: addiu       $sp, $sp, -0x18
    ctx->r29 = ADD32(ctx->r29, -0X18);
    // 0x80801224: lui         $v1, 0x8013
    ctx->r3 = S32(0X8013 << 16);
    // 0x80801228: sw          $s0, 0x10($sp)
    MEM_W_STORE(0X10, ctx->r29, ctx->r16);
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
        MEM_W_STORE(0X14, ctx->r29, ctx->r31);
            goto L_80801260;
    }
    // 0x80801248: sw          $ra, 0x14($sp)
    MEM_W_STORE(0X14, ctx->r29, ctx->r31);
    // 0x8080124C: or          $a0, $s0, $zero
    ctx->r4 = ctx->r16 | 0;
    // 0x80801250: jal         0x8F000004
    ctx->r31 = (gpr)(int32_t)0x80801258u;
    // 0x80801254: sw          $a1, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r5);
    rs64_host_ram_ok(rdram, ctx);
        goto after_0;
    // 0x80801254: sw          $a1, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r5);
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
    MEM_W_STORE(0X0, ctx->r16, ctx->r2);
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
    MEM_W_STORE(0X14, ctx->r29, ctx->r16);
    // 0x80801328: sw          $ra, 0x1C($sp)
    MEM_W_STORE(0X1C, ctx->r29, ctx->r31);
    // 0x8080132C: sw          $s1, 0x18($sp)
    MEM_W_STORE(0X18, ctx->r29, ctx->r17);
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
    ctx->r31 = (gpr)(int32_t)0x808013A8u;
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

#include "recomp.h"
#include "funcs.h"
#include "librecomp/sections.h"

static FuncEntry section_1_text_funcs[] = {
    { .func = prout_bounded_00000000, .offset = 0x00000000, .rom_size = 0x00000064 },
};
static RelocEntry section_1_text_relocs[] = {
};
static FuncEntry section_3_recomp_patch_funcs[] = {
    { .func = getNpcCurrentHealth, .offset = 0x00000140, .rom_size = 0x00000064 },
    { .func = initFactor5Mutex, .offset = 0x00000000, .rom_size = 0x0000005C },
    { .func = setNpcHealth, .offset = 0x0000005C, .rom_size = 0x000000E4 },
    { .func = getNpcMissingHealth, .offset = 0x00000218, .rom_size = 0x000000A4 },
    { .func = emitProfilerBarSegment, .offset = 0x000003A0, .rom_size = 0x00000548 },
    { .func = dealDamageToNpc, .offset = 0x000001A4, .rom_size = 0x00000074 },
    { .func = getNpcHealthPercentage, .offset = 0x000002BC, .rom_size = 0x000000E4 },
};
static RelocEntry section_3_recomp_patch_relocs[] = {
    { .offset = 0x00000034, .target_section_offset = 0x0002AEC0, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000044, .target_section_offset = 0x00032FD0, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000104, .target_section_offset = 0x8F000004, .target_section = 65534, .type = R_MIPS_26 }, 
    { .offset = 0x00000180, .target_section_offset = 0x8F000004, .target_section = 65534, .type = R_MIPS_26 }, 
    { .offset = 0x000001EC, .target_section_offset = 0x8F000004, .target_section = 65534, .type = R_MIPS_26 }, 
    { .offset = 0x00000278, .target_section_offset = 0x8F000004, .target_section = 65534, .type = R_MIPS_26 }, 
    { .offset = 0x0000033C, .target_section_offset = 0x8F000004, .target_section = 65534, .type = R_MIPS_26 }, 
    { .offset = 0x0000043C, .target_section_offset = 0x000070A0, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x0000045C, .target_section_offset = 0x000070A0, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000734, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000768, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x000007AC, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x000007E8, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000808, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000824, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000848, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000868, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x0000088C, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x000008B0, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x000008D0, .target_section_offset = 0x00007934, .target_section = 1, .type = R_MIPS_26 }, 
};
static FuncEntry section_5_recomp_export_funcs[] = {
    { .func = rs64_patches_sanity, .offset = 0x00000080, .rom_size = 0x0000000C },
    { .func = recomp_printf, .offset = 0x00000000, .rom_size = 0x00000080 },
};
static RelocEntry section_5_recomp_export_relocs[] = {
    { .offset = 0x00000040, .target_section_offset = 0x00035B90, .target_section = 1, .type = R_MIPS_26 }, 
    { .offset = 0x00000060, .target_section_offset = 0x8F000000, .target_section = 65534, .type = R_MIPS_26 }, 
};
static SectionTableEntry section_table[] = {
    { .rom_addr = 0x00000000, .ram_addr = 0x80801000, .size = 0x00000064, .funcs = section_1_text_funcs, .num_funcs = ARRLEN(section_1_text_funcs), .relocs = section_1_text_relocs, .num_relocs = ARRLEN(section_1_text_relocs), .index = 1 },
    { .rom_addr = 0x00000064, .ram_addr = 0x80801064, .size = 0x000008E8, .funcs = section_3_recomp_patch_funcs, .num_funcs = ARRLEN(section_3_recomp_patch_funcs), .relocs = section_3_recomp_patch_relocs, .num_relocs = ARRLEN(section_3_recomp_patch_relocs), .index = 3 },
    { .rom_addr = 0x0000094C, .ram_addr = 0x8080194C, .size = 0x0000008C, .funcs = section_5_recomp_export_funcs, .num_funcs = ARRLEN(section_5_recomp_export_funcs), .relocs = section_5_recomp_export_relocs, .num_relocs = ARRLEN(section_5_recomp_export_relocs), .index = 5 },
};
const size_t num_sections = 13;
static int overlay_sections_by_index[] = {
    -1,
};

static const StaticPatchHook static_patch_hooks[] = {
    { 0, 0, 0, NULL, 0 }
};

static const StaticPatchInstruction static_patch_instructions[] = {
    { 0, 0, 0, 0 }
};

static FunctionExport export_table[] = {
    { "rs64_patches_sanity", 0x808019CC },
    { "recomp_printf", 0x8080194C },
    { NULL, 0 }
};

static const char* event_names[] = {
    NULL
};

static const ManualPatchSymbol manual_patch_symbols[] = {
    { 0x8F000000, rs64_host_puts },
    { 0x8F000004, rs64_host_ram_ok },
    { 0, NULL }
};

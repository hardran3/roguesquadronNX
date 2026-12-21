//
// RT64
//

#pragma once

// Referenced from zstd.

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#if defined(__ARM_NEON)
#include <arm_neon.h>
#endif

static unsigned bitScanForward64(uint64_t val) {
    assert(val != 0);

#if defined(_MSC_VER) && defined(_WIN64)
#if STATIC_BMI2 == 1
    return (unsigned)_tzcnt_u64(val);
#else
    if (val != 0) {
        unsigned long r;
        _BitScanForward64(&r, val);
        return (unsigned)r;
    }
    else {
        /* Should not reach this code path */
        __assume(0);
    }
#endif
#elif (defined(__GNUC__) && (__GNUC__ >= 4)) || defined(__clang__)
    return (unsigned)__builtin_ctzll(val);
#elif defined(__ICCARM__)
    return (unsigned)__builtin_ctzll(val);
#else
    static_assert(false, "bitScanForward64 not implemented for this compiler.");
#endif
}

namespace RT64 {
    struct TMEMHasher {
        static const uint32_t CurrentHashVersion = 5;

        static bool needsToHashRowsIndividually(const LoadTile &loadTile, uint32_t width) {
            // When using 32-bit formats, TMEM contents are split in half in the lower and upper half, so the size per row is effectively
            // the same as a 16-bit format as far as TMEM is concerned.
            const bool RGBA32 = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
            uint32_t drawBytesPerRow = std::max(width << (RGBA32 ? G_IM_SIZ_16b : loadTile.siz) >> 1U, 1U);
            uint32_t tmemBytesPerRow = loadTile.line << 3;
            return tmemBytesPerRow > drawBytesPerRow;
        }

        static uint64_t hash(const uint8_t *TMEM, const LoadTile &loadTile, uint16_t width, uint16_t height, uint32_t tlut, uint32_t version) {
            const uint32_t TMEMBytes = 4096;
            const uint32_t TMEMMask8 = 4095;
            const uint32_t TMEMMask16 = 2047;
            XXH3_state_t xxh3;
            XXH3_64bits_reset(&xxh3);
            const bool RGBA32 = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
            const bool usesTLUT = tlut > 0;
            bool halfTMEM = RGBA32;
            
            // Version 3 fixes an error where using TLUT did not mask the address to the lower half of TMEM.
            if ((version >= 3) && usesTLUT) {
                halfTMEM = true;
            }

            const uint32_t tmemSize = halfTMEM ? (TMEMBytes >> 1) : TMEMBytes;
            const uint32_t drawBytesPerRow = std::max(uint32_t(width) << (RGBA32 ? G_IM_SIZ_16b : loadTile.siz) >> 1U, 1U);
            const uint32_t drawBytesTotal = (loadTile.line << 3) * (height - 1) + drawBytesPerRow;
            const uint32_t tmemMask = halfTMEM ? TMEMMask16 : TMEMMask8;
            const uint32_t tmemAddress = (loadTile.tmem << 3) & tmemMask;
            uint64_t tlutBitset[4] = {};
            auto hashUpdate = [&](const uint8_t *tmemBytes, uint32_t byteCount) {
                XXH3_64bits_update(&xxh3, tmemBytes, byteCount);

                // Version 5: with TLUT on, only the palette entries the tile uses are hashed.
                // Build a bitset of the texel indices from the tile bytes; the scan stops once the bitset is full.
                if ((version >= 5) && usesTLUT) {
                    if (loadTile.siz == G_IM_SIZ_4b) {
                        if (tlutBitset[0] == UINT16_MAX) {
                            return;
                        }
                        struct NibbleTable {
                            uint64_t v[256];
                            NibbleTable() {
                                for (uint32_t b = 0; b < 256; b++) {
                                    v[b] = (1ULL << (b & 0xFU)) | (1ULL << ((b >> 4U) & 0xFU));
                                }
                            }
                        };
                        static const NibbleTable nibbleTable;
                        uint32_t mask = uint32_t(tlutBitset[0]);
                        uint32_t i = 0;
#if defined(__ARM_NEON)
                        // 32 bytes per step: map each nibble to its bit with vqtbl and OR the lanes.
                        const uint8x16_t tabLo = { 1, 2, 4, 8, 16, 32, 64, 128, 0, 0, 0, 0, 0, 0, 0, 0 };
                        const uint8x16_t tabHi = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 4, 8, 16, 32, 64, 128 };
                        const uint8x16_t nibbleMask = vdupq_n_u8(0x0F);
                        auto orReduce = [](uint8x16_t v) -> uint32_t {
                            uint8x8_t a = vorr_u8(vget_low_u8(v), vget_high_u8(v));
                            a = vorr_u8(a, vext_u8(a, a, 4));
                            a = vorr_u8(a, vext_u8(a, a, 2));
                            a = vorr_u8(a, vext_u8(a, a, 1));
                            return vget_lane_u8(a, 0);
                        };
                        uint8x16_t accLo = vdupq_n_u8(0), accHi = vdupq_n_u8(0);
                        auto add32 = [&](const uint8_t *bytes) {
                            const uint8x16_t v0 = vld1q_u8(bytes);
                            const uint8x16_t v1 = vld1q_u8(bytes + 16);
                            const uint8x16_t lo0 = vandq_u8(v0, nibbleMask), hi0 = vshrq_n_u8(v0, 4);
                            const uint8x16_t lo1 = vandq_u8(v1, nibbleMask), hi1 = vshrq_n_u8(v1, 4);
                            const uint8x16_t loA = vorrq_u8(vqtbl1q_u8(tabLo, lo0), vqtbl1q_u8(tabLo, hi0));
                            const uint8x16_t loB = vorrq_u8(vqtbl1q_u8(tabLo, lo1), vqtbl1q_u8(tabLo, hi1));
                            accLo = vorrq_u8(accLo, vorrq_u8(loA, loB));
                            const uint8x16_t hiA = vorrq_u8(vqtbl1q_u8(tabHi, lo0), vqtbl1q_u8(tabHi, hi0));
                            const uint8x16_t hiB = vorrq_u8(vqtbl1q_u8(tabHi, lo1), vqtbl1q_u8(tabHi, hi1));
                            accHi = vorrq_u8(accHi, vorrq_u8(hiA, hiB));
                        };
                        // Unroll four steps (128 bytes) per fullness check and reduce.
                        for (; i + 128 <= byteCount; i += 128) {
                            add32(tmemBytes + i);
                            add32(tmemBytes + i + 32);
                            add32(tmemBytes + i + 64);
                            add32(tmemBytes + i + 96);
                            mask |= orReduce(accLo) | (orReduce(accHi) << 8);
                            accLo = vdupq_n_u8(0);
                            accHi = vdupq_n_u8(0);
                            if (mask == 0xFFFF) {
                                tlutBitset[0] = UINT16_MAX;
                                return;
                            }
                        }
                        for (; i + 32 <= byteCount; i += 32) {
                            add32(tmemBytes + i);
                        }
                        mask |= orReduce(accLo) | (orReduce(accHi) << 8);
                        for (; i < byteCount; i++) {
                            mask |= uint32_t(nibbleTable.v[tmemBytes[i]]);
                        }
#else
                        uint64_t a0 = tlutBitset[0], a1 = 0, a2 = 0, a3 = 0;
                        for (; i + 4 <= byteCount; i += 4) {
                            a0 |= nibbleTable.v[tmemBytes[i]];
                            a1 |= nibbleTable.v[tmemBytes[i + 1]];
                            a2 |= nibbleTable.v[tmemBytes[i + 2]];
                            a3 |= nibbleTable.v[tmemBytes[i + 3]];
                            if ((i & 63) == 60) {
                                mask |= uint32_t(a0 | a1 | a2 | a3);
                                if (mask == 0xFFFF) {
                                    tlutBitset[0] = UINT16_MAX;
                                    return;
                                }
                            }
                        }
                        mask |= uint32_t(a0 | a1 | a2 | a3);
                        for (; i < byteCount; i++) {
                            mask |= uint32_t(nibbleTable.v[tmemBytes[i]]);
                        }
#endif
                        tlutBitset[0] = uint64_t(mask);
                    }
                    else {
                        if ((tlutBitset[0] & tlutBitset[1] & tlutBitset[2] & tlutBitset[3]) == UINT64_MAX) {
                            return;
                        }
#if defined(__ARM_NEON)
                        // Run 68: mark each seen byte value in a 256-byte table (one store per byte, no RMW),
                        // then build the bitset with NEON. Fullness is checked with a NEON min every 512 bytes.
                        alignas(16) uint8_t present[256];
                        const uint8x16_t zero = vdupq_n_u8(0);
                        for (uint32_t j = 0; j < 256; j += 16) {
                            vst1q_u8(present + j, zero);
                        }
                        const uint8x16_t weights16 = { 1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128 };
                        uint32_t i = 0;
                        bool full = false;
                        while (i < byteCount) {
                            const uint32_t end = (i + 512 < byteCount) ? (i + 512) : byteCount;
                            for (; i < end; i++) {
                                present[tmemBytes[i]] = 1;
                            }
                            if (end < byteCount) {
                                uint8x16_t m = vld1q_u8(present);
                                for (uint32_t j = 16; j < 256; j += 16) {
                                    m = vminq_u8(m, vld1q_u8(present + j));
                                }
                                if (vminvq_u8(m) != 0) {
                                    full = true;
                                    break;
                                }
                            }
                        }
                        if (full) {
                            tlutBitset[0] = UINT64_MAX;
                            tlutBitset[1] = UINT64_MAX;
                            tlutBitset[2] = UINT64_MAX;
                            tlutBitset[3] = UINT64_MAX;
                            return;
                        }
                        for (uint32_t word = 0; word < 4; word++) {
                            uint64_t bits = 0;
                            for (uint32_t chunk = 0; chunk < 4; chunk++) {
                                const uint8x16_t v = vld1q_u8(present + word * 64 + chunk * 16);
                                const uint8x16_t masked = vandq_u8(vtstq_u8(v, v), weights16);
                                const uint32_t lo = vaddlv_u8(vget_low_u8(masked));
                                const uint32_t hi = vaddlv_u8(vget_high_u8(masked));
                                bits |= uint64_t(lo | (hi << 8)) << (chunk * 16);
                            }
                            tlutBitset[word] |= bits;
                        }
#else
                        // Table driven so the per-byte dependency chain is broken.
                        struct ByteTable {
                            uint64_t mask[256];
                            uint8_t word[256];
                            ByteTable() {
                                for (uint32_t b = 0; b < 256; b++) {
                                    mask[b] = 1ULL << (b & 0x3FU);
                                    word[b] = uint8_t(b >> 6U);
                                }
                            }
                        };
                        static const ByteTable byteTable;
                        uint64_t w[4] = { tlutBitset[0], tlutBitset[1], tlutBitset[2], tlutBitset[3] };
                        uint32_t i = 0;
                        while (i < byteCount) {
                            const uint32_t end = (i + 64 < byteCount) ? (i + 64) : byteCount;
                            for (; i < end; i++) {
                                const uint32_t b = tmemBytes[i];
                                w[byteTable.word[b]] |= byteTable.mask[b];
                            }
                            if ((w[0] & w[1] & w[2] & w[3]) == UINT64_MAX) {
                                break;
                            }
                        }
                        tlutBitset[0] = w[0]; tlutBitset[1] = w[1]; tlutBitset[2] = w[2]; tlutBitset[3] = w[3];
#endif
                    }
                }
            };

            auto hashTMEM = [&](uint32_t tmemBaseAddress, uint32_t tmemOrAddress, uint32_t byteCount, bool oddRow) {
                assert((tmemBaseAddress < tmemSize) && "Base address must be masked within the bounds of the TMEM size.");

                // Too many bytes to hash in a single step. Wrap around TMEM and hash the rest.
                if ((tmemBaseAddress + byteCount) > tmemSize) {
                    const uint32_t firstBytes = (tmemSize - tmemBaseAddress);
                    hashUpdate(&TMEM[tmemBaseAddress | tmemOrAddress], firstBytes);

                    // Start hashing from the start of TMEM.
                    byteCount = std::min(byteCount - firstBytes, tmemBaseAddress);
                    tmemBaseAddress = 0;
                }

                // Version 4 fixes an error where odd row word swapping was not considered when hashing rows individually.
                if (oddRow && (version >= 4)) {
                    uint32_t wordCount = byteCount / 8;
                    if (wordCount > 0) {
                        hashUpdate(&TMEM[tmemBaseAddress | tmemOrAddress], wordCount * 8);
                        tmemBaseAddress += wordCount * 8;
                        byteCount -= wordCount * 8;
                    }
                    
                    if (byteCount > 4) {
                        hashUpdate(&TMEM[tmemBaseAddress | tmemOrAddress], byteCount - 4);
                        hashUpdate(&TMEM[(tmemBaseAddress + 4) | tmemOrAddress], 4);
                    }
                    else if (byteCount > 0) {
                        hashUpdate(&TMEM[(tmemBaseAddress + 4) | tmemOrAddress], byteCount);
                    }
                }
                else {
                    hashUpdate(&TMEM[tmemBaseAddress | tmemOrAddress], byteCount);
                }
            };

            // Version 2 introduces the ability to hash row by row because not all bytes of the line in TMEM are used.
            if ((version >= 2) && TMEMHasher::needsToHashRowsIndividually(loadTile, width)) {
                uint32_t tmemBytesPerRow = loadTile.line << 3;
                for (uint32_t i = 0; i < height; i++) {
                    hashTMEM((tmemAddress + i * tmemBytesPerRow) & tmemMask, 0x0, drawBytesPerRow, i & 1);
                }

                if (RGBA32) {
                    for (uint32_t i = 0; i < height; i++) {
                        hashTMEM((tmemAddress + i * tmemBytesPerRow) & tmemMask, tmemSize, drawBytesPerRow, i & 1);
                    }
                }
            }
            else {
                hashTMEM(tmemAddress, 0x0, drawBytesTotal, false);

                if (RGBA32) {
                    hashTMEM(tmemAddress, tmemSize, drawBytesTotal, false);
                }
            }

            // Encode more parameters into the hash that affect the final RGBA32 output.
            static_assert(sizeof(width) == 2, "Hash must use 16-bit width.");
            static_assert(sizeof(height) == 2, "Hash must use 16-bit height.");
            static_assert(sizeof(tlut) == 4, "Hash must use 32-bit TLUT.");
            static_assert(sizeof(loadTile.line) == 2, "Hash must use 16-bit line.");
            static_assert(sizeof(loadTile.siz) == 1, "Hash must use 8-bit siz.");
            static_assert(sizeof(loadTile.fmt) == 1, "Hash must use 8-bit fmt.");
            // Run 67: one update with the same 12 bytes in the same order instead of 6 small updates.
            uint8_t metaBytes[12];
            std::memcpy(metaBytes + 0, &width, 2);
            std::memcpy(metaBytes + 2, &height, 2);
            std::memcpy(metaBytes + 4, &tlut, 4);
            std::memcpy(metaBytes + 8, &loadTile.line, 2);
            metaBytes[10] = loadTile.siz;
            metaBytes[11] = loadTile.fmt;
            bool metaHashed = false;

            // If TLUT is active, we also hash the corresponding palette bytes.
            if (usesTLUT) {
                const bool CI4 = (loadTile.siz == G_IM_SIZ_4b);
                const int32_t paletteOffset = CI4 ? (loadTile.palette << 7) : 0;
                const int32_t paletteAddress = (TMEMBytes >> 1) + paletteOffset;

                // Version 5 stores a bitset of all the indices that should be hashed.
                if (version >= 5) {
                    // Gather the used palette entries in index order and hash them in one update.
                    // The bytes fed to XXH3 are the same as updating one 8-byte entry at a time.
                    uint8_t paletteBytes[0x800 + 16];
                    uint32_t paletteByteCount = 0;
                    const uint32_t bitsetCount = CI4 ? 1 : 4;
                    if (CI4 && (tlutBitset[0] == UINT16_MAX)) {
                        memcpy(paletteBytes, &TMEM[paletteAddress], 0x80);
                        paletteByteCount = 0x80;
                    }
                    else {
                        for (uint32_t i = 0; i < bitsetCount; i++) {
                            uint64_t bits = tlutBitset[i];
                            while (bits > 0) {
                                if (bits == UINT64_MAX) {
                                    memcpy(paletteBytes + paletteByteCount, &TMEM[paletteAddress + i * 0x200], 0x200);
                                    paletteByteCount += 0x200;
                                    break;
                                }
                                const uint32_t bitsetIndex = bitScanForward64(bits);
                                const uint32_t paletteIndex = (i * 0x40) + bitsetIndex;
                                memcpy(paletteBytes + paletteByteCount, &TMEM[paletteAddress + paletteIndex * 8], 8);
                                paletteByteCount += 8;
                                bits &= bits - 1;
                            }
                        }
                    }
                    std::memcpy(paletteBytes + paletteByteCount, metaBytes, sizeof(metaBytes));
                    paletteByteCount += sizeof(metaBytes);
                    XXH3_64bits_update(&xxh3, paletteBytes, paletteByteCount);
                    metaHashed = true;
                }
                else {
                    const int32_t bytesToHash = CI4 ? 0x80 : 0x800;
                    XXH3_64bits_update(&xxh3, &TMEM[paletteAddress], bytesToHash);
                }
            }

            if (!metaHashed) {
                XXH3_64bits_update(&xxh3, metaBytes, sizeof(metaBytes));
            }

            return XXH3_64bits_digest(&xxh3);
        }

        static bool requiresRawTMEM(const LoadTile &loadTile, uint16_t width, uint16_t height) {
            const uint32_t TMEMBytes = 4096;
            const bool RGBA32 = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
            const uint32_t tmemSize = RGBA32 ? (TMEMBytes >> 1) : TMEMBytes;
            const uint32_t lastRowBytes = width << std::min(loadTile.siz, uint8_t(G_IM_SIZ_16b)) >> 1;
            const uint32_t bytesToHash = (loadTile.line << 3) * (height - 1) + lastRowBytes;
            return (bytesToHash > tmemSize);
        }
    };
};
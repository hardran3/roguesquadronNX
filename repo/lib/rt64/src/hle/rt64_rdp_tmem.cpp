//
// RT64
//

#include "rt64_rdp_tmem.h"
#include "common/rt64_rs64_env.h"

#include <cassert>
#include <chrono>
#include <cinttypes>
#include <cstdlib>
#include <cstring>

#include "xxHash/xxh3.h"

#include "common/rt64_tmem_hasher.h"

#include "rt64_state.h"

namespace RT64 {
#if defined(__SWITCH__)
    // Upload diagnostics (printed with [tprof]): where the per-pair upload time goes.
    volatile long long g_tex_calls = 0, g_tex_memo = 0, g_tex_hash_ns = 0, g_tex_queued = 0, g_tex_copy_ns = 0, g_tex_hasher_ns = 0;
    volatile long long g_tex_tmem_calls = 0, g_tex_tmem_ns = 0, g_tex_tmem_queued = 0;
    // Run 65: block load composition for [loadprof2].
    volatile long long g_ld_block_calls = 0, g_ld_block_words = 0, g_ld_block_bytes = 0, g_ld_block_fast = 0, g_ld_block_slow = 0;
    // Run 60: texture hash time per format bucket (index = siz | (fmt ? 4 : 0) | (tlut ? 8 : 0)).
    volatile long long g_th_total_ns[16] = {}, g_th_copy_ns[16] = {}, g_th_hasher_ns[16] = {}, g_th_calls[16] = {}, g_th_bytes[16] = {}, g_th_rows[16] = {}, g_th_rowwise[16] = {};
    // ROGUESQ_LOG_TPROF=1: per-tile timing for [tprof]. Off by default; the clock reads cost CPU time.
    static inline long long tex_dbg_ns() {
        static const bool on = rs64env::on("ROGUESQ_LOG_TPROF");
        if (!on) {
            return 0;
        }
        return (long long)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
#endif

    // Hash texel words written before this tile's own load as zero: a partial load leaves stale bytes from earlier textures in the sampled area, and they differ run to run. ROGUESQ_TEX_HASH_ALL_TMEM=1 restores upstream hashing.
    static void copyTMEMForHash(const RDP &rdp, const LoadTile &loadTile, uint32_t tlut, uint64_t (&hashTMEM)[RDP_TMEM_WORDS], bool paletteOnly = false) {
        static const bool hashAllTMEM = rs64env::on("ROGUESQ_TEX_HASH_ALL_TMEM");
        if (hashAllTMEM) {
            memcpy(hashTMEM, rdp.TMEM, sizeof(hashTMEM));
            return;
        }

        const bool RGBA32 = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
        const uint32_t texelWords = ((tlut > 0) && !RGBA32) ? (RDP_TMEM_WORDS >> 1) : RDP_TMEM_WORDS;
        const uint32_t baseTag = rdp.tmemWordTags[loadTile.tmem & RDP_TMEM_MASK64];
        uint32_t i = 0;
#if defined(__ARM_NEON)
        // Four 32-bit tags cover four 64-bit TMEM words. Duplicate each mask lane to make 64-bit masks.
        const uint32x4_t baseVec = vdupq_n_u32(baseTag);
        const int32x4_t zeroVec = vdupq_n_s32(0);
        for (; i + 4 <= texelWords; i += 4) {
            const uint32x4_t tags = vld1q_u32(&rdp.tmemWordTags[i]);
            const uint32x4_t keep = vcgeq_s32(vreinterpretq_s32_u32(vsubq_u32(tags, baseVec)), zeroVec);
            const uint64x2_t m0 = vreinterpretq_u64_u32(vzip1q_u32(keep, keep));
            const uint64x2_t m1 = vreinterpretq_u64_u32(vzip2q_u32(keep, keep));
            const uint64x2_t w0 = vld1q_u64(&rdp.TMEM[i]);
            const uint64x2_t w1 = vld1q_u64(&rdp.TMEM[i + 2]);
            vst1q_u64(&hashTMEM[i], vandq_u64(w0, m0));
            vst1q_u64(&hashTMEM[i + 2], vandq_u64(w1, m1));
        }
#endif
        // Copy and mask in one branchless pass: words written before the tile's own load are zeroed.
        for (; i < texelWords; i++) {
            const uint64_t keep = 0ULL - uint64_t(static_cast<int32_t>(rdp.tmemWordTags[i] - baseTag) >= 0);
            hashTMEM[i] = rdp.TMEM[i] & keep;
        }
        if (texelWords < RDP_TMEM_WORDS) {
            if (paletteOnly && (loadTile.siz == G_IM_SIZ_4b)) {
                // CI4 hashes only one 128-byte palette slot. Skip copying the rest of the upper half.
                const uint32_t palWord = texelWords + (uint32_t(loadTile.palette) << 4);
                if (palWord + 16 <= RDP_TMEM_WORDS) {
                    memcpy(&hashTMEM[palWord], &rdp.TMEM[palWord], 16 * sizeof(uint64_t));
                }
                else {
                    memcpy(&hashTMEM[texelWords], &rdp.TMEM[texelWords], (RDP_TMEM_WORDS - texelWords) * sizeof(uint64_t));
                }
            }
            else {
                memcpy(&hashTMEM[texelWords], &rdp.TMEM[texelWords], (RDP_TMEM_WORDS - texelWords) * sizeof(uint64_t));
            }
        }
    }

    // Mask-copies only the TMEM words that TMEMHasher::hash reads for this tile. The hash reads the tile's
    // byte span (rows are inside it), the upper half for RGBA32, and the palette when TLUT is on. Other words are not read.
    // ROGUESQ_TEX_HASH_CHECK=1 validates this against the full copy on every 64th new hash.
    static void copyTMEMForHashRange(const RDP &rdp, const LoadTile &loadTile, uint16_t width, uint16_t height, uint32_t tlut,
                                     uint64_t (&hashTMEM)[RDP_TMEM_WORDS], bool paletteOnly) {
        static const bool hashAllTMEM = rs64env::on("ROGUESQ_TEX_HASH_ALL_TMEM");
        if (hashAllTMEM) {
            memcpy(hashTMEM, rdp.TMEM, sizeof(hashTMEM));
            return;
        }
        if ((width == 0) || (height == 0)) {
            copyTMEMForHash(rdp, loadTile, tlut, hashTMEM, paletteOnly);
            return;
        }

        const bool RGBA32 = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
        const bool usesTLUT = tlut > 0;
        const bool halfTMEM = RGBA32 || usesTLUT;
        const uint32_t tmemSize = halfTMEM ? (RDP_TMEM_BYTES >> 1) : RDP_TMEM_BYTES;
        const uint32_t tmemMask = tmemSize - 1;
        const uint32_t baseTag = rdp.tmemWordTags[loadTile.tmem & RDP_TMEM_MASK64];
        const uint32_t drawBytesPerRow = std::max(uint32_t(width) << (RGBA32 ? G_IM_SIZ_16b : loadTile.siz) >> 1U, 1U);
        const uint32_t drawBytesTotal = (uint32_t(loadTile.line) << 3) * uint32_t(height - 1) + drawBytesPerRow;
        const uint32_t tmemAddress = (uint32_t(loadTile.tmem) << 3) & tmemMask;

        auto fillBytes = [&](uint32_t byteStart, uint32_t byteCount, bool masked) {
            if (byteCount == 0) {
                return;
            }

            uint32_t w0 = byteStart >> 3;
            uint32_t w1 = (byteStart + byteCount + 7) >> 3;
            if (w1 > RDP_TMEM_WORDS) {
                w1 = RDP_TMEM_WORDS;
            }

            if (masked) {
                for (uint32_t w = w0; w < w1; w++) {
                    const uint64_t keep = 0ULL - uint64_t(static_cast<int32_t>(rdp.tmemWordTags[w] - baseTag) >= 0);
                    hashTMEM[w] = rdp.TMEM[w] & keep;
                }
            }
            else {
                for (uint32_t w = w0; w < w1; w++) {
                    hashTMEM[w] = rdp.TMEM[w];
                }
            }
        };
        auto fillSpan = [&](uint32_t orAddr, bool masked) {
            uint32_t first = drawBytesTotal;
            if ((tmemAddress + drawBytesTotal) > tmemSize) {
                first = tmemSize - tmemAddress;
            }

            fillBytes(orAddr + tmemAddress, first, masked);
            if (first < drawBytesTotal) {
                uint32_t rest = drawBytesTotal - first;
                if (rest > tmemAddress) {
                    rest = tmemAddress;
                }

                fillBytes(orAddr, rest, masked);
            }
        };

        if (paletteOnly) {
            // TLUT on, not RGBA32: tmemSize is 2048 and the texels are in the lower half.
            fillSpan(0, true);
            if ((loadTile.siz == G_IM_SIZ_4b) && (((RDP_TMEM_WORDS >> 1) + (uint32_t(loadTile.palette) << 4) + 16) <= RDP_TMEM_WORDS)) {
                const uint32_t palWord = (RDP_TMEM_WORDS >> 1) + (uint32_t(loadTile.palette) << 4);
                memcpy(&hashTMEM[palWord], &rdp.TMEM[palWord], 16 * sizeof(uint64_t));
            }
            else {
                memcpy(&hashTMEM[RDP_TMEM_WORDS >> 1], &rdp.TMEM[RDP_TMEM_WORDS >> 1], (RDP_TMEM_WORDS >> 1) * sizeof(uint64_t));
            }
        }
        else {
            fillSpan(0, true);
            if (RGBA32) {
                fillSpan(RDP_TMEM_BYTES >> 1, true);
                if (usesTLUT) {
                    // Palette entries are read from the upper half at arbitrary positions.
                    fillBytes(RDP_TMEM_BYTES >> 1, RDP_TMEM_BYTES >> 1, true);
                }
            }
        }
    }

    // TextureManager

    void TextureManager::uploadEmpty(State *state, TextureCache *textureCache, uint64_t creationFrame, uint16_t width, uint16_t height, uint64_t replacementHash) {
        if (hashSet.find(replacementHash) == hashSet.end()) {
            hashSet.insert(replacementHash);
            textureCache->queueGPUUploadTMEM(replacementHash, creationFrame, nullptr, 0, width, height, 0, LoadTile(), false);
        }
    }

    uint64_t TextureManager::uploadTMEM(State *state, const LoadTile &loadTile, TextureCache *textureCache, uint64_t creationFrame, uint16_t byteOffset, uint16_t byteCount, uint16_t width, uint16_t height, uint32_t tlut) {
#if defined(__SWITCH__)
        const long long t_dbg0 = tex_dbg_ns();
        g_tex_tmem_calls++;
#endif
        XXH3_state_t xxh3;
        XXH3_64bits_reset(&xxh3);
        const uint8_t *TMEM = reinterpret_cast<const uint8_t *>(state->rdp->TMEM);

        // A palette upload passes no tile size and hashes its bytes as they are.
        uint64_t hashTMEM[RDP_TMEM_WORDS];
        const bool isTile = (width > 0) && (height > 0);
        if (isTile) {
            copyTMEMForHash(*state->rdp, loadTile, tlut, hashTMEM);
        }

        const uint8_t *hashBytes = isTile ? reinterpret_cast<const uint8_t *>(hashTMEM) : TMEM;
        XXH3_64bits_update(&xxh3, &hashBytes[byteOffset], byteCount);
        XXH3_64bits_update(&xxh3, &byteOffset, sizeof(byteOffset));
        XXH3_64bits_update(&xxh3, &byteCount, sizeof(byteCount));
        const uint64_t hash = XXH3_64bits_digest(&xxh3);
        if (hashSet.insert(hash).second) {
            textureCache->queueGPUUploadTMEM(hash, creationFrame, TMEM, RDP_TMEM_BYTES, width, height, 0, LoadTile(), false);
#if defined(__SWITCH__)
            g_tex_tmem_queued++;
#endif
        }
        
        // Dump memory contents into a file if the process is active.
        if (!state->dumpingTexturesDirectory.empty()) {
            // Since width and height are not exactly guaranteed to be sane values when using raw TMEM, ensure we only dump textures when the values make sense.
            const bool validTextureCheck = (width > 0x0) && (height > 0x0);
            const bool bigTextureCheck = (width > 0x1000) || (height > 0x1000);
            if (validTextureCheck && !bigTextureCheck) {
                dumpTexture(hash, state, loadTile, width, height, tlut);
            }
        }

#if defined(__SWITCH__)
        g_tex_tmem_ns += tex_dbg_ns() - t_dbg0;
#endif
        return hash;
    }

    uint64_t TextureManager::uploadTexture(State *state, const LoadTile &loadTile, TextureCache *textureCache, uint64_t creationFrame, uint16_t width, uint16_t height, uint32_t tlut) {
#if defined(__SWITCH__)
        const long long t_dbg0 = tex_dbg_ns();
        g_tex_calls++;
#endif
        const uint8_t *TMEM = reinterpret_cast<const uint8_t *>(state->rdp->TMEM);

        // TMEM only changes through loads, and each one bumps tmemLoadTag: until the next load, the same tile hashes the same, and draws reuse their texture many times.
        struct HashMemo {
            LoadTile tile;
            uint16_t width;
            uint16_t height;
            uint32_t tlut;
            uint64_t hash;
        };
        static const RDP *s_memoRDP = nullptr;
        static uint32_t s_memoTag = 0;
        static std::vector<HashMemo> s_memo;
        if ((s_memoRDP != state->rdp.get()) || (s_memoTag != state->rdp->tmemLoadTag)) {
            s_memoRDP = state->rdp.get();
            s_memoTag = state->rdp->tmemLoadTag;
            s_memo.clear();
        }
        uint64_t hash = 0;
        bool memoHit = false;
        for (const HashMemo &m : s_memo) {
            if ((m.width == width) && (m.height == height) && (m.tlut == tlut) && (memcmp(&m.tile, &loadTile, sizeof(LoadTile)) == 0)) {
                hash = m.hash;
                memoHit = true;
                break;
            }
        }

#if defined(__SWITCH__)
        long long t_dbgCopy0 = 0, t_dbgCopy1 = 0, t_dbgHash1 = 0;
#endif
        if (!memoHit) {
#if defined(__SWITCH__)
            t_dbgCopy0 = tex_dbg_ns();
#endif
            uint64_t hashTMEM[RDP_TMEM_WORDS];
            const bool paletteOnly = (tlut > 0) && !((loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA));
            copyTMEMForHashRange(*state->rdp, loadTile, width, height, tlut, hashTMEM, paletteOnly);
#if defined(__SWITCH__)
            t_dbgCopy1 = tex_dbg_ns();
#endif

            hash = TMEMHasher::hash(reinterpret_cast<const uint8_t *>(hashTMEM), loadTile, width, height, tlut, TMEMHasher::CurrentHashVersion);
#if defined(__SWITCH__)
            t_dbgHash1 = tex_dbg_ns();
            g_tex_copy_ns += t_dbgCopy1 - t_dbgCopy0;
            g_tex_hasher_ns += t_dbgHash1 - t_dbgCopy1;
            // Validate the range copy against the old full copy on every 64th new hash (ROGUESQ_TEX_HASH_CHECK=1).
            static const bool s_hashCheck = rs64env::on("ROGUESQ_TEX_HASH_CHECK");
            static uint64_t s_hashCheckN = 0, s_hashCheckBad = 0;
            if (s_hashCheck && ((++s_hashCheckN & 63) == 0)) {
                uint64_t refTMEM[RDP_TMEM_WORDS];
                copyTMEMForHash(*state->rdp, loadTile, tlut, refTMEM, paletteOnly);
                const uint64_t refHash = TMEMHasher::hash(reinterpret_cast<const uint8_t *>(refTMEM), loadTile, width, height, tlut, TMEMHasher::CurrentHashVersion);
                if (refHash != hash) {
                    s_hashCheckBad++;
                    if (s_hashCheckBad <= 8) {
                        std::fprintf(stderr, "[hashcheck] MISMATCH fmt=%u siz=%u tmem=%u line=%u w=%u h=%u tlut=%u got=%016llX ref=%016llX\n",
                            unsigned(loadTile.fmt), unsigned(loadTile.siz), unsigned(loadTile.tmem), unsigned(loadTile.line),
                            unsigned(width), unsigned(height), unsigned(tlut), (unsigned long long)hash, (unsigned long long)refHash);
                    }
                }
                if ((s_hashCheckN % 4096) == 0) {
                    std::fprintf(stderr, "[hashcheck] checks=%llu mismatches=%llu\n", (unsigned long long)s_hashCheckN, (unsigned long long)s_hashCheckBad);
                }
            }
#endif
            if (s_memo.size() < 16) {
                s_memo.push_back({ loadTile, width, height, tlut, hash });
            }
        }
#if defined(__SWITCH__)
        if (memoHit) {
            g_tex_memo++;
        }
        else {
            const long long t_dbgEnd = tex_dbg_ns();
            g_tex_hash_ns += t_dbgEnd - t_dbg0;
            const int hb = int(loadTile.siz & 3) | (loadTile.fmt ? 4 : 0) | (tlut ? 8 : 0);
            const bool RGBA32h = (loadTile.siz == G_IM_SIZ_32b) && (loadTile.fmt == G_IM_FMT_RGBA);
            const uint32_t dbfpr = std::max(uint32_t(width) << (RGBA32h ? G_IM_SIZ_16b : loadTile.siz) >> 1U, 1U);
            const bool rowwise = TMEMHasher::needsToHashRowsIndividually(loadTile, width);
            const uint32_t tmemBpr = loadTile.line << 3;
            const uint32_t hgt = (height > 0) ? height : 1;
            const uint64_t hbytes = (rowwise ? (uint64_t(dbfpr) * hgt) : (uint64_t(tmemBpr) * (hgt - 1) + dbfpr)) + ((tlut > 0) ? ((loadTile.siz == G_IM_SIZ_4b) ? 0x80ull : 0x800ull) : 0ull);
            g_th_total_ns[hb] += t_dbgEnd - t_dbg0;
            g_th_copy_ns[hb] += t_dbgCopy1 - t_dbgCopy0;
            g_th_hasher_ns[hb] += t_dbgHash1 - t_dbgCopy1;
            g_th_calls[hb] += 1;
            g_th_bytes[hb] += (long long)hbytes;
            g_th_rows[hb] += rowwise ? hgt : 1;
            g_th_rowwise[hb] += rowwise ? 1 : 0;
        }
#endif

        // Even on a memo hit: the texture cache may have evicted the hash since.
        if (hashSet.insert(hash).second) {
            textureCache->queueGPUUploadTMEM(hash, creationFrame, TMEM, RDP_TMEM_BYTES, width, height, tlut, loadTile, true);
#if defined(__SWITCH__)
            g_tex_queued++;
#endif
        }

        // Dump memory contents into a file if the process is active.
        if (!state->dumpingTexturesDirectory.empty()) {
            dumpTexture(hash, state, loadTile, width, height, tlut);
        }

        return hash;
    }

#if defined(__SWITCH__)
    // Run 60: print per-format hash cost and the XXH3 baseline, then reset the buckets.
    void rs64TextureHashProfilePrint() {
        static bool s_base = false;
        if (!s_base) {
            s_base = true;
            static uint8_t zeros[2048] = {};
            const auto t0 = std::chrono::steady_clock::now();
            volatile uint64_t sink = 0;
            for (int i = 0; i < 200; i++) sink = sink ^ XXH3_64bits(zeros, sizeof(zeros));
            const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 200.0;
            std::fprintf(stderr, "[hashbase] xxh3 2048B=%.2fus\n", us);
        }
        static const char *sizName[4] = { "4b", "8b", "16b", "32b" };
        static const char *fmtName[4] = { "RGBA", "YUV", "CI", "IA" };
        for (int b = 0; b < 16; b++) {
            const long long n = g_th_calls[b];
            if (n == 0) continue;
            const double dn = double(n);
            std::fprintf(stderr, "[hashprof] %s/%s%s n=%lld us=%.2f copy=%.2f hash=%.2f bytes=%.0f rows=%.0f rowwise=%.0f%%\n",
                sizName[b & 3], fmtName[(b >> 2) & 3], (b & 8) ? "+T" : "",
                n, g_th_total_ns[b] / 1000.0 / dn, g_th_copy_ns[b] / 1000.0 / dn, g_th_hasher_ns[b] / 1000.0 / dn,
                double(g_th_bytes[b]) / dn, double(g_th_rows[b]) / dn, 100.0 * double(g_th_rowwise[b]) / dn);
            g_th_total_ns[b] = g_th_copy_ns[b] = g_th_hasher_ns[b] = g_th_calls[b] = g_th_bytes[b] = g_th_rows[b] = g_th_rowwise[b] = 0;
        }
    }
#endif

    void TextureManager::dumpTexture(uint64_t hash, State *state, const LoadTile &loadTile, uint16_t width, uint16_t height, uint32_t tlut) {
        if (dumpedSet.find(hash) != dumpedSet.end()) {
            return;
        }

        // Insert into set regardless of whether the dump is successful or not.
        dumpedSet.insert(hash);
        
        // Dump the entirety of TMEM.
        char baseName[64];
        snprintf(baseName, sizeof(baseName), "%016" PRIx64 ".v%u", hash, TMEMHasher::CurrentHashVersion);
        std::filesystem::path dumpTmemPath = state->dumpingTexturesDirectory / (std::string(baseName) + ".tmem");
        std::ofstream dumpTmemStream(dumpTmemPath, std::ios::binary);
        if (dumpTmemStream.is_open()) {
            const char *TMEM = reinterpret_cast<const char *>(state->rdp->TMEM);
            dumpTmemStream.write(TMEM, RDP_TMEM_BYTES);
            dumpTmemStream.close();
        }

        // Dump the RDRAM last loaded into the TMEM address pointed to by the tile. Required for generating hashes used by Rice.
        const LoadOperation &loadOp = state->rdp->rice.lastLoadOpByTMEM[loadTile.tmem];
        uint32_t rdramStart = loadOp.texture.address;
        uint32_t rdramCount = 0;
        uint32_t commonBytesOffset = (loadOp.tile.uls >> 2) << loadOp.texture.siz >> 1;
        uint32_t commonBytesPerRow = loadOp.texture.width << loadOp.texture.siz >> 1;
        if (loadOp.type == LoadOperation::Type::Block) {
            uint32_t wordCount = ((loadOp.tile.lrs - loadOp.tile.uls) >> (4 - loadOp.tile.siz)) + 1;
            rdramStart = loadOp.texture.address + commonBytesOffset + commonBytesPerRow * loadOp.tile.ult;
            rdramCount = (wordCount << 3);

            // Increase the amount of RDRAM dumped by textures that require padding when using load block.
            commonBytesPerRow = std::max(commonBytesPerRow, uint32_t(loadTile.line) << 3U);
        }
        else if (loadOp.type == LoadOperation::Type::Tile) {
            uint32_t rowCount = 1 + ((loadOp.tile.lrt >> 2) - (loadOp.tile.ult >> 2));
            uint32_t tileWidth = ((loadOp.tile.lrs >> 2) - (loadOp.tile.uls >> 2));
            uint32_t wordsPerRow = (tileWidth >> (4 - loadOp.tile.siz)) + 1;
            rdramStart = loadOp.texture.address + commonBytesOffset + commonBytesPerRow * (loadOp.tile.ult >> 2);
            rdramCount = rowCount * commonBytesPerRow;
        }
        
        // Dump more RDRAM if necessary if it doesn't cover what the tile could possibly sample.
        uint32_t loadTileBpr = width << loadTile.siz >> 1;
        rdramCount = std::max(rdramCount, std::max(loadTileBpr, commonBytesPerRow) * height);

        if (rdramCount > 0) {
            std::filesystem::path dumpRdramPath = state->dumpingTexturesDirectory / (std::string(baseName) + ".rice.rdram");
            std::ofstream dumpRdramStream(dumpRdramPath, std::ios::binary);
            if (dumpRdramStream.is_open()) {
                const char *RDRAM = reinterpret_cast<const char *>(state->RDRAM);
                dumpRdramStream.write(&RDRAM[rdramStart], rdramCount);
                dumpRdramStream.close();
            }

            std::filesystem::path dumpRdramInfoPath = state->dumpingTexturesDirectory / (std::string(baseName) + ".rice.json");
            std::ofstream dumpRdramInfoStream(dumpRdramInfoPath);
            if (dumpRdramInfoStream.is_open()) {
                json jroot;
                jroot["tile"] = loadOp.tile;
                jroot["type"] = loadOp.type;
                jroot["texture"] = loadOp.texture;
                dumpRdramInfoStream << std::setw(4) << jroot << std::endl;
                dumpRdramInfoStream.close();
            }
        }
        
        // Repeat a similar process for dumping the palette.
        if (tlut > 0) {
            const bool CI4 = (loadTile.siz == G_IM_SIZ_4b);
            const int32_t paletteTMEM = (RDP_TMEM_WORDS >> 1) + (CI4 ? (loadTile.palette << 4) : 0);
            const LoadOperation &paletteLoadOp = state->rdp->rice.lastLoadOpByTMEM[paletteTMEM];
            uint32_t paletteBytesOffset = (paletteLoadOp.tile.uls >> 2) << paletteLoadOp.texture.siz >> 1;
            uint32_t paletteBytesPerRow = paletteLoadOp.texture.width << paletteLoadOp.texture.siz >> 1;
            const uint32_t rowCount = 1 + ((paletteLoadOp.tile.lrt >> 2) - (paletteLoadOp.tile.ult >> 2));
            const uint32_t wordsPerRow = ((paletteLoadOp.tile.lrs >> 2) - (paletteLoadOp.tile.uls >> 2)) + 1;
            uint32_t paletteRdramStart = paletteLoadOp.texture.address + paletteBytesOffset + paletteBytesPerRow * (paletteLoadOp.tile.ult >> 2);
            uint32_t paletteRdramCount = (rowCount - 1) * paletteBytesPerRow + (wordsPerRow << 3);
            if (paletteRdramCount > 0) {
                std::filesystem::path dumpPaletteRdramPath = state->dumpingTexturesDirectory / (std::string(baseName) + ".rice.palette.rdram");
                std::ofstream dumpPaletteRdramStream(dumpPaletteRdramPath, std::ios::binary);
                if (dumpPaletteRdramStream.is_open()) {
                    const char *RDRAM = reinterpret_cast<const char *>(state->RDRAM);
                    dumpPaletteRdramStream.write(&RDRAM[paletteRdramStart], paletteRdramCount);
                    dumpPaletteRdramStream.close();
                }
            }

            std::filesystem::path dumpPaletteRdramInfoPath = state->dumpingTexturesDirectory / (std::string(baseName) + ".rice.palette.json");
            std::ofstream dumpPaletteRdramInfoStream(dumpPaletteRdramInfoPath);
            if (dumpPaletteRdramInfoStream.is_open()) {
                json jroot;
                jroot["tile"] = paletteLoadOp.tile;
                jroot["type"] = paletteLoadOp.type;
                jroot["texture"] = paletteLoadOp.texture;
                dumpPaletteRdramInfoStream << std::setw(4) << jroot << std::endl;
                dumpPaletteRdramInfoStream.close();
            }
        }

        // Dump the parameters of the tile into a JSON file.
        std::filesystem::path dumpTilePath = state->dumpingTexturesDirectory / (std::string(baseName) + ".tile.json");
        std::ofstream dumpTileStream(dumpTilePath);
        if (dumpTileStream.is_open()) {
            json jroot;
            jroot["tile"] = loadTile;
            jroot["width"] = width;
            jroot["height"] = height;

            // Serialize the TLUT into an enum instead.
            if (tlut == G_TT_RGBA16) {
                jroot["tlut"] = LoadTLUT::RGBA16;
            }
            else if (tlut == G_TT_IA16) {
                jroot["tlut"] = LoadTLUT::IA16;
            }
            else {
                jroot["tlut"] = LoadTLUT::None;
            }

            dumpTileStream << std::setw(4) << jroot << std::endl;
            dumpTileStream.close();
        }
    }

    void TextureManager::removeHashes(const std::vector<uint64_t> &hashes) {
        for (uint64_t hash : hashes) {
            hashSet.erase(hash);
        }
    }
};
/* This file is part of the dynarmic project.
 * SPDX-License-Identifier: 0BSD
 */

#pragma once

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

#include <mcl/stdint.hpp>

namespace Dynarmic::Backend::X64 {

/// The tables that describe emitted code taken from another JIT with the same configuration.
/// They are read in place, so JITs that map the same image share them. Offsets count from the
/// start of the code buffer. Each table is sorted by its first member.
struct CodeImage {
    static constexpr u64 MAGIC = 0x3130474D49434E59;  // "YNCIMG01"

    struct Header {
        u64 magic;
        u64 code_size;
        u64 prelude_size;
        u64 constant_count;
        std::array<u64, 6> config;
        u64 block_count;
        u64 patch_count;
        u64 fastmem_count;
        u64 do_not_fastmem_count;
        u64 guest_range_count;
        u64 guest_word_count;
    };
    struct Block {
        u64 location;
        u64 guest_begin;
        u64 guest_end;
        u32 entrypoint;
        u32 size;
    };
    enum class PatchKind : u32 { Jg,
                                 Jz,
                                 Jmp,
                                 MovRcx };
    struct Patch {
        u64 target;
        u32 offset;
        PatchKind kind;
    };
    struct Fastmem {
        u32 rip;
        u32 resume_rip;
        u32 callback;
        u32 recompile;
        u64 marker_location;
        u64 marker_inst;
    };
    struct DoNotFastmem {
        u64 location;
        u64 inst;
    };
    /// Guest instructions that the code was translated from.
    struct GuestRange {
        u64 begin;
        u64 word_count;
    };

    const Header* header;
    std::span<const Block> blocks;
    std::span<const Patch> patches;
    std::span<const Fastmem> fastmem;
    std::span<const DoNotFastmem> do_not_fastmem;
    std::span<const GuestRange> guest_ranges;
    std::span<const u32> guest_words;

    static std::optional<CodeImage> Parse(std::span<const u8> bytes) {
        CodeImage image{};
        if (bytes.size() < sizeof(Header)) {
            return std::nullopt;
        }
        image.header = reinterpret_cast<const Header*>(bytes.data());
        const Header& h = *image.header;
        if (h.magic != MAGIC) {
            return std::nullopt;
        }
        size_t offset = sizeof(Header);
        const auto take = [&]<typename T>(std::span<const T>& table, u64 count) {
            if (count > (bytes.size() - offset) / sizeof(T)) {
                return false;
            }
            table = {reinterpret_cast<const T*>(bytes.data() + offset), static_cast<size_t>(count)};
            offset += table.size_bytes();
            return true;
        };
        if (!take(image.blocks, h.block_count) || !take(image.patches, h.patch_count)
            || !take(image.fastmem, h.fastmem_count) || !take(image.do_not_fastmem, h.do_not_fastmem_count)
            || !take(image.guest_ranges, h.guest_range_count) || !take(image.guest_words, h.guest_word_count)) {
            return std::nullopt;
        }
        return image;
    }

    const Block* FindBlock(u64 location) const {
        const auto it = std::ranges::lower_bound(blocks, location, {}, &Block::location);
        return it != blocks.end() && it->location == location ? &*it : nullptr;
    }

    std::span<const Patch> FindPatches(u64 target) const {
        const auto range = std::ranges::equal_range(patches, target, {}, &Patch::target);
        return {range.begin(), range.end()};
    }

    const Fastmem* FindFastmem(u64 rip) const {
        const auto it = std::ranges::lower_bound(fastmem, rip, {}, &Fastmem::rip);
        return it != fastmem.end() && it->rip == rip ? &*it : nullptr;
    }
};

/// Builds the bytes that CodeImage::Parse reads.
struct CodeImageBuilder {
    CodeImage::Header header{};
    std::vector<CodeImage::Block> blocks;
    std::vector<CodeImage::Patch> patches;
    std::vector<CodeImage::Fastmem> fastmem;
    std::vector<CodeImage::DoNotFastmem> do_not_fastmem;
    std::vector<CodeImage::GuestRange> guest_ranges;
    std::vector<u32> guest_words;

    std::vector<u8> Build() {
        std::ranges::sort(blocks, {}, &CodeImage::Block::location);
        std::ranges::sort(patches, {}, &CodeImage::Patch::target);
        std::ranges::sort(fastmem, {}, &CodeImage::Fastmem::rip);
        header.magic = CodeImage::MAGIC;
        header.block_count = blocks.size();
        header.patch_count = patches.size();
        header.fastmem_count = fastmem.size();
        header.do_not_fastmem_count = do_not_fastmem.size();
        header.guest_range_count = guest_ranges.size();
        header.guest_word_count = guest_words.size();

        std::vector<u8> out;
        const auto append = [&](const auto& table) {
            const auto bytes = std::as_bytes(std::span{table});
            const size_t offset = out.size();
            out.resize(offset + bytes.size());
            std::memcpy(out.data() + offset, bytes.data(), bytes.size());
        };
        append(std::span{&header, 1});
        append(blocks);
        append(patches);
        append(fastmem);
        append(do_not_fastmem);
        append(guest_ranges);
        append(guest_words);
        return out;
    }
};

}  // namespace Dynarmic::Backend::X64

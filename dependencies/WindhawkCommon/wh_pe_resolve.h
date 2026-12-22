#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace wh_common::pe {

struct PeImageView {
    const uint8_t* base = nullptr;
    size_t imageSize = 0;
    const IMAGE_NT_HEADERS* nt = nullptr;
    const IMAGE_SECTION_HEADER* sections = nullptr;
    WORD numSections = 0;

    bool IsRvaInBounds(uint32_t rva, size_t len) const noexcept {
        return base != nullptr &&
               static_cast<size_t>(rva) < imageSize &&
               len <= imageSize - static_cast<size_t>(rva);
    }

    bool Init(HMODULE module) noexcept {
        base = nullptr;
        imageSize = 0;
        nt = nullptr;
        sections = nullptr;
        numSections = 0;

        if (!module) {
            return false;
        }

        const auto* raw = reinterpret_cast<const uint8_t*>(module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(raw);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
            dos->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) ||
            dos->e_lfanew > 0x100000) {
            return false;
        }

        const auto* headers =
            reinterpret_cast<const IMAGE_NT_HEADERS*>(raw + dos->e_lfanew);
        if (headers->Signature != IMAGE_NT_SIGNATURE ||
            headers->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR_MAGIC) {
            return false;
        }

        const size_t imgSize = headers->OptionalHeader.SizeOfImage;
        const size_t minImgSize =
            static_cast<size_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS);
        if (imgSize < minImgSize ||
            headers->OptionalHeader.SizeOfHeaders > imgSize) {
            return false;
        }

        const auto* firstSection = IMAGE_FIRST_SECTION(headers);
        const size_t secTableOffset =
            static_cast<size_t>(reinterpret_cast<const uint8_t*>(firstSection) - raw);
        const size_t secTableBytes =
            static_cast<size_t>(headers->FileHeader.NumberOfSections) *
            sizeof(IMAGE_SECTION_HEADER);
        if (secTableOffset > imgSize ||
            secTableBytes > imgSize - secTableOffset) {
            return false;
        }

        base = raw;
        imageSize = imgSize;
        nt = headers;
        sections = firstSection;
        numSections = headers->FileHeader.NumberOfSections;
        return true;
    }

    bool FindSection(const char* name, uint32_t& outRva, uint32_t& outSize) const noexcept {
        outRva = 0;
        outSize = 0;
        if (!base || !sections || !name) {
            return false;
        }
        const size_t nameLen = std::strlen(name);
        if (nameLen == 0 || nameLen > IMAGE_SIZEOF_SHORT_NAME) {
            return false;
        }
        for (WORD i = 0; i < numSections; ++i) {
            const auto& sec = sections[i];
            if (std::memcmp(sec.Name, name, nameLen) == 0 &&
                (nameLen == IMAGE_SIZEOF_SHORT_NAME || sec.Name[nameLen] == '\0')) {
                const uint32_t start = sec.VirtualAddress;
                if (static_cast<size_t>(start) >= imageSize) {
                    return false;
                }
                size_t len = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
                if (len > imageSize - static_cast<size_t>(start)) {
                    len = imageSize - static_cast<size_t>(start);
                }
                outRva = start;
                outSize = static_cast<uint32_t>(len);
                return outSize > 0;
            }
        }
        return false;
    }

    bool GetDataDirectory(WORD entryIndex, uint32_t& outRva, uint32_t& outSize) const noexcept {
        outRva = 0;
        outSize = 0;
        if (!nt || entryIndex >= nt->OptionalHeader.NumberOfRvaAndSizes) {
            return false;
        }
        const auto& dir = nt->OptionalHeader.DataDirectory[entryIndex];
        if (!dir.VirtualAddress || !dir.Size || !IsRvaInBounds(dir.VirtualAddress, dir.Size)) {
            return false;
        }
        outRva = dir.VirtualAddress;
        outSize = dir.Size;
        return true;
    }

#if defined(_M_AMD64) || defined(__x86_64__)
    bool GetExceptionTable(const RUNTIME_FUNCTION*& outEntries, size_t& outCount) const noexcept {
        outEntries = nullptr;
        outCount = 0;
        uint32_t rva = 0;
        uint32_t size = 0;
        if (!GetDataDirectory(IMAGE_DIRECTORY_ENTRY_EXCEPTION, rva, size) ||
            size < sizeof(RUNTIME_FUNCTION)) {
            return false;
        }
        outEntries = reinterpret_cast<const RUNTIME_FUNCTION*>(base + rva);
        outCount = size / sizeof(RUNTIME_FUNCTION);
        return outCount > 0;
    }

    const RUNTIME_FUNCTION* FindRuntimeFunction(uint32_t rva) const noexcept {
        const RUNTIME_FUNCTION* entries = nullptr;
        size_t count = 0;
        if (!GetExceptionTable(entries, count)) {
            return nullptr;
        }
        size_t lo = 0;
        size_t hi = count;
        while (lo < hi) {
            const size_t mid = lo + (hi - lo) / 2;
            const auto& entry = entries[mid];
            if (rva < entry.BeginAddress) {
                hi = mid;
            } else if (rva >= entry.EndAddress) {
                lo = mid + 1;
            } else {
                return &entry;
            }
        }
        return nullptr;
    }

    uint32_t ResolveChainedRootFunctionRva(uint32_t rva, int maxDepth = 8) const noexcept {
        const RUNTIME_FUNCTION* rf = FindRuntimeFunction(rva);
        if (!rf) {
            return 0;
        }
        for (int depth = 0; depth < maxDepth; ++depth) {
            uint32_t unwindRva = rf->UnwindData;
            if (unwindRva & 1u) {
                unwindRva &= ~1u;
                if (!IsRvaInBounds(unwindRva, sizeof(RUNTIME_FUNCTION))) {
                    break;
                }
                rf = reinterpret_cast<const RUNTIME_FUNCTION*>(base + unwindRva);
                continue;
            }
            if (!IsRvaInBounds(unwindRva, 4)) {
                break;
            }
            const uint8_t* unwind = base + unwindRva;
            const uint8_t flags = static_cast<uint8_t>((unwind[0] >> 3) & 0x1Fu);
            if ((flags & 0x4u /* UNW_FLAG_CHAININFO */) == 0) {
                return rf->BeginAddress;
            }
            const uint8_t countOfCodes = unwind[2];
            const size_t alignedCodes = static_cast<size_t>((countOfCodes + 1u) & ~1u);
            const size_t chainedOffset = 4u + alignedCodes * 2u;
            if (!IsRvaInBounds(unwindRva, chainedOffset + sizeof(RUNTIME_FUNCTION))) {
                break;
            }
            rf = reinterpret_cast<const RUNTIME_FUNCTION*>(unwind + chainedOffset);
        }
        return 0;
    }
#endif
};

}  // namespace wh_common::pe

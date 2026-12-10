/**
 * @file VirtualStripSlots.h
 * @brief Column slots of the virtual strip: every strip position gets the same length, the strip sits at the start or
 *        the end of its slot, so strips of different length form the columns (or rows) of one matrix.
 * @note The ETS script NEO_UpdateVirtualStripStartIndices computes the same start positions for the UI.
 */
#pragma once

#include <cstdint>

namespace VirtualStripSlots
{
    /// ETS "Streifen als Matrix-Spalten" (2 bit)
    enum Align : uint8_t
    {
        Off = 0,        ///< strips one after another
        AlignStart = 1, ///< first LED at the start of the slot, the gap at its end
        AlignEnd = 2,   ///< last LED at the end of the slot, the gap at its start
    };

    /// ETS maximum of the column length
    static constexpr uint16_t kMaxSlotLength = 8191;
    /// All slots together: the highest LED number a segment can address (segment start/end are 14 bit)
    static constexpr uint16_t kMaxLayoutLeds = 16383;

    /**
     * @brief Slot length in effect: the configured one, 0 = the longest strip.
     * @param lengths LED count of every strip that gets a slot, 0 = strip without LEDs (keeps its slot)
     * @return 0 (strips one after another) when slots are off, a strip is longer than the slot, the slot exceeds
     *         kMaxSlotLength or count x slot exceeds kMaxLayoutLeds
     */
    inline uint16_t slotLength(uint8_t align, uint16_t configured, const uint16_t* lengths, uint8_t count)
    {
        if ((align != AlignStart && align != AlignEnd) || !lengths || count == 0) return 0;
        uint16_t longest = 0;
        for (uint8_t i = 0; i < count; ++i)
            if (lengths[i] > longest) longest = lengths[i];
        const uint16_t slot = configured ? configured : longest;
        if (slot == 0 || slot > kMaxSlotLength || longest > slot) return 0;
        if (static_cast<uint32_t>(count) * slot > kMaxLayoutLeds) return 0;
        return slot;
    }

    /** @brief 0-based virtual start of a strip with ledCount LEDs in slot number slot (0-based). */
    inline uint32_t slotStart(uint8_t slot, uint16_t slotLength, uint16_t ledCount, uint8_t align)
    {
        const uint32_t base = static_cast<uint32_t>(slot) * slotLength;
        return (align == AlignEnd && ledCount < slotLength) ? base + (slotLength - ledCount) : base;
    }
} // namespace VirtualStripSlots

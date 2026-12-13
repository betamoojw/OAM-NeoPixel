/**
 * @file EffektketteSync.h
 * @brief Effektkette sync telegram: EM bytes and effect time of the master, cue follow and brightness of the slave
 * @note Free of KO and module state so the host test (test/Test-ChainSync.ps1) compiles it with the OFM sources.
 *
 * @copyright Copyright (c) 2026 Erkan Çolak - OpenKNX (Licensed under GNU GPL v3.0)
 */
#pragma once

#include "EffektManager.h"
#include <string.h>

namespace EffektketteSync
{
    /// Bytes in use of the 14-byte KO "Effektkette Sync" (layout: NeoPixelBusModule::composeSyncPayload)
    static constexpr uint8_t kPayloadLen = 14;
    static constexpr uint8_t kStateLen = 12;     ///< state bytes 0-11; bytes 12-13 carry the effect time
    static constexpr uint8_t kLegacyLen = 9;   ///< telegram length of a master before the EM bytes
    static constexpr uint8_t kEmByte = 9;      ///< running EM of the master (0 = none)
    static constexpr uint8_t kCueByte = 10;    ///< cue number of that EM (1-based)
    static constexpr uint8_t kCueBriByte = 11; ///< cue brightness, 0 without an EM
    static constexpr uint32_t kFollowLostMs = 10000; ///< master silent this long (3 heartbeats of 3 s): own state again
    static constexpr uint8_t kFlagPower = 0x01;      ///< byte 0: segment on
    static constexpr uint8_t kFlagTime = 0x02;       ///< byte 0: bytes 12-13 carry the master's effect time
    static constexpr uint8_t kFlagTimeHigh = 0x04;   ///< byte 0: that word is bits 16-31, else bits 0-15
    static constexpr uint8_t kTimeOverlapShift = 3;  ///< byte 0 bits 3-4: bits 14-15 of the time, with the high word
    static constexpr uint8_t kTimeOverlapMask = 0x18;
    static constexpr uint8_t kFlagPaused = 0x20;     ///< byte 0: the master's segment is on and paused (EM pause)
    static constexpr uint8_t kTimeByte = 12;         ///< effect time word, high byte first
    static constexpr int32_t kTimeDeadbandMs = 80;   ///< a slave keeps its effect time while it is this close to the master's

    /// ETS "Effektkette: Slave folgt" (2 bit)
    static constexpr uint8_t kFollowAll = 0;    ///< power, brightness, colour, effect and EM of the master
    static constexpr uint8_t kFollowEmOnly = 1; ///< only a running EM of the master; otherwise the own state

    /**
     * @brief A command on the master between two telegrams: power, brightness or EM changed; without a running EM
     *        also effect, speed or colour. A heartbeat, the cue progress and the pause of a running EM are no command.
     * @param prev last received payload (kPayloadLen bytes), nullptr = none received yet: nothing to compare, no command
     */
    inline bool masterCommandChanged(const uint8_t* prev, const uint8_t* cur)
    {
        if (!prev) return false;
        if ((prev[0] & kFlagPower) != (cur[0] & kFlagPower) || prev[7] != cur[7] || prev[kEmByte] != cur[kEmByte])
            return true;
        if (cur[kEmByte] != EM_NONE) return false;
        return memcmp(prev + 1, cur + 1, 8) != 0; // effect, speed, R, G, B, WW, brightness, CW
    }

    /** @brief Master: the state bytes changed (power and pause bit, bytes 1-11); the effect time is no change. */
    inline bool stateChanged(const uint8_t* prev, const uint8_t* cur)
    {
        return (prev[0] & (kFlagPower | kFlagPaused)) != (cur[0] & (kFlagPower | kFlagPaused)) ||
               memcmp(prev + 1, cur + 1, kStateLen - 1) != 0;
    }

    /** @brief Slave: what a telegram does to its pause. */
    enum class ChainPause : uint8_t
    {
        Keep,   ///< nothing
        Pause,  ///< pause the segment like the master, after it has drawn a frame
        Resume, ///< the master runs again: resume the segment paused by the chain
    };

    /**
     * @brief Slave: follow the master's pause on a shown segment.
     * @param segmentPaused the slave's segment is paused (by the chain, or off)
     * @param chainPaused the chain paused it
     */
    inline ChainPause chainPauseAction(bool masterPaused, bool visible, bool segmentPaused, bool chainPaused)
    {
        if (masterPaused) return (visible && !segmentPaused) ? ChainPause::Pause : ChainPause::Keep;
        return (chainPaused && visible && segmentPaused) ? ChainPause::Resume : ChainPause::Keep;
    }

    /**
     * @brief Master: bytes 12-13 and the time flags of byte 0 from its effect time.
     * @param high bits 16-31 in bytes 12-13 and bits 14-15 in byte 0 bits 3-4; else bits 0-15
     */
    inline void writeEffectTime(uint32_t timeMs, bool high, uint8_t* payload)
    {
        const uint16_t word = high ? static_cast<uint16_t>(timeMs >> 16) : static_cast<uint16_t>(timeMs);
        const uint8_t overlap = high ? static_cast<uint8_t>(((timeMs >> 14) & 0x3u) << kTimeOverlapShift) : 0;
        payload[0] = static_cast<uint8_t>((payload[0] & ~(kFlagTime | kFlagTimeHigh | kTimeOverlapMask)) | kFlagTime |
                                          (high ? kFlagTimeHigh : 0) | overlap);
        payload[kTimeByte] = static_cast<uint8_t>(word >> 8);
        payload[kTimeByte + 1] = static_cast<uint8_t>(word);
    }

    /**
     * @brief Master: time word of a telegram, low and high in turn.
     * @param running the master has an effect time to send (effect set, segment on; during an EM pause it stands);
     *        else no time, and the low word next: a slave running meanwhile is ahead, the low word corrects up to
     *        32767 ms in one step
     * @param pendingFlags byte 0 of an earlier telegram this one replaces before it reached the bus, else 0: its word
     *        goes again, so the bus keeps the low/high order
     * @param highNext in: word for this telegram, out: word for the next one
     * @param lastTimeMs in: time of the last telegram with a time, out: this one's; a time below it (effect started
     *        again) sends the low word first; a high word first would set a slave whose time modulo 65536 is 32768
     *        or more just below 2^32, where a sunrise slave stops; a step back of 2^32 - 65536 ms or more is the
     *        wrap of the time, no restart
     */
    inline void writeMasterTime(uint32_t timeMs, bool running, uint8_t pendingFlags, bool& highNext,
                                uint32_t& lastTimeMs, uint8_t* payload)
    {
        if (pendingFlags & kFlagTime) highNext = (pendingFlags & kFlagTimeHigh) != 0;
        if (!running)
        {
            highNext = false;
            return;
        }
        if (timeMs < lastTimeMs && lastTimeMs - timeMs < 0xFFFF0000u) highNext = false;
        lastTimeMs = timeMs;
        writeEffectTime(timeMs, highNext, payload);
        highNext = !highNext;
    }

    /**
     * @brief Slave: its effect time after a telegram.
     *        Low word: shift by the signed difference, unless it is within kTimeDeadbandMs (latency jitter).
     *        High word: bits 14-31 of the master, bits 0-15 the own ones; the two overlapping bits decide a carry.
     *        Right while the own bits 0-15 are -32768..+16384 ms from the master's (after one low word: the latency).
     * @return local unchanged without a time in the telegram (older master) or within the deadband
     */
    inline uint32_t followEffectTime(const uint8_t* payload, uint32_t local)
    {
        if (!(payload[0] & kFlagTime)) return local;
        const uint16_t word = static_cast<uint16_t>((payload[kTimeByte] << 8) | payload[kTimeByte + 1]);
        if (payload[0] & kFlagTimeHigh)
        {
            const uint32_t base = (static_cast<uint32_t>(word) << 16) |
                                  (static_cast<uint32_t>((payload[0] & kTimeOverlapMask) >> kTimeOverlapShift) << 14);
            const int32_t offset = static_cast<int16_t>(static_cast<uint16_t>(local - base));
            return base + static_cast<uint32_t>(offset);
        }
        const int32_t diff = static_cast<int16_t>(static_cast<uint16_t>(word - static_cast<uint16_t>(local)));
        if (diff > -kTimeDeadbandMs && diff < kTimeDeadbandMs) return local;
        return local + static_cast<uint32_t>(diff);
    }

    /** @brief Master: write bytes 9-11 from its EM controller. */
    inline void writeEmState(const EffektManagerController& em, uint8_t* payload)
    {
        const bool running = em.isRunning();
        payload[kEmByte] = running ? em.activeEmId() : EM_NONE;
        payload[kCueByte] = running ? em.activeCueNum() : 0;
        payload[kCueBriByte] = running ? em.cueBrightness() : 0;
    }

    /**
     * @brief Slave: copy a received telegram into out[kPayloadLen]; bytes an older master does not send stay 0.
     * @return false for a telegram shorter than kLegacyLen (out untouched)
     */
    inline bool readPayload(const uint8_t* in, uint8_t len, uint8_t* out)
    {
        if (!in || len < kLegacyLen) return false;
        memset(out, 0, kPayloadLen);
        memcpy(out, in, len < kPayloadLen ? len : kPayloadLen);
        return true;
    }

    /** @brief Slave: cue brightness of a payload; 255 without an EM (also for a 9-byte telegram, padded with 0). */
    inline uint8_t cueBrightnessOf(const uint8_t* payload)
    {
        return payload[kEmByte] != EM_NONE ? payload[kCueBriByte] : 255;
    }

    /**
     * @brief Slave: own cue with the EM and cue number the master runs.
     * @return nullptr when the slave has no such enabled EM or cue
     */
    inline const EffektCue* followCue(const EffektManagerData* emData, uint8_t emId, uint8_t cueNum)
    {
        if (!emData || emId == EM_NONE || emId > EM_COUNT || cueNum == 0 || cueNum > EM_CUE_COUNT) return nullptr;
        const EffektManagerData& em = emData[emId - 1];
        if (!em.header.isEnabled() || cueNum > em.header.cueCount) return nullptr;
        return &em.cues[cueNum - 1];
    }

    /**
     * @brief Slave: apply the cue (again) - another EM or cue than the one shown, or the segment's effect is
     *        not the cue's effect (local effect command since the last telegram).
     */
    inline bool cueNeedsApply(uint8_t shownEm, uint8_t shownCue, uint8_t emId, uint8_t cueNum,
                              const Effect* current, const Effect* cueEffect)
    {
        return shownEm != emId || shownCue != cueNum || current != cueEffect;
    }

    /**
     * @brief Slave follows the master (mode 2), unless "Lokal hat Vorrang" (policy 1) after a local command.
     */
    inline bool followsMaster(uint8_t syncMode, uint8_t overridePolicy, bool localOverride)
    {
        return syncMode == 2 && !(overridePolicy == 1 && localOverride);
    }

    /**
     * @brief Slave shows a state of the master's EM (last applied telegram had an EM: own cue or the master's
     *        effect at the cue brightness), not its own direct state.
     */
    inline bool showsMasterEm(uint8_t syncMode, uint8_t overridePolicy, bool localOverride, bool masterEmShown)
    {
        return masterEmShown && followsMaster(syncMode, overridePolicy, localOverride);
    }

    /**
     * @brief Slave's own direct state (the saved* fields a local command, a scene or the Studio write).
     * @note Kept aside while the slave shows the master's EM: a local command then lasts until the next telegram.
     */
    struct OwnState
    {
        bool valid;
        uint8_t r, g, b, ww, cw;
        uint16_t kelvin;
        uint8_t r2, g2, b2, ww2, cw2;
        bool effectValid;
        uint8_t effectType;
        bool lastWasEffect;
        uint8_t scene;
    };

    /** @brief OwnState from the saved* fields of a segment config. */
    template <typename Cfg> inline OwnState savedState(const Cfg& cfg)
    {
        OwnState s;
        s.valid = cfg.savedValid;
        s.r = cfg.savedR; s.g = cfg.savedG; s.b = cfg.savedB; s.ww = cfg.savedWW; s.cw = cfg.savedCW;
        s.kelvin = cfg.savedKelvin;
        s.r2 = cfg.savedSecondaryR; s.g2 = cfg.savedSecondaryG; s.b2 = cfg.savedSecondaryB;
        s.ww2 = cfg.savedSecondaryWW; s.cw2 = cfg.savedSecondaryCW;
        s.effectValid = cfg.savedEffectValid;
        s.effectType = cfg.savedEffectType;
        s.lastWasEffect = cfg.savedLastWasEffect;
        s.scene = cfg.savedSceneNumber;
        return s;
    }

    /** @brief Write an OwnState back into the saved* fields. */
    template <typename Cfg> inline void restoreSaved(Cfg& cfg, const OwnState& s)
    {
        cfg.savedValid = s.valid;
        cfg.savedR = s.r; cfg.savedG = s.g; cfg.savedB = s.b; cfg.savedWW = s.ww; cfg.savedCW = s.cw;
        cfg.savedKelvin = s.kelvin;
        cfg.savedSecondaryR = s.r2; cfg.savedSecondaryG = s.g2; cfg.savedSecondaryB = s.b2;
        cfg.savedSecondaryWW = s.ww2; cfg.savedSecondaryCW = s.cw2;
        cfg.savedEffectValid = s.effectValid;
        cfg.savedEffectType = s.effectType;
        cfg.savedLastWasEffect = s.lastWasEffect;
        cfg.savedSceneNumber = s.scene;
    }

    /** @brief Cfg variant of showsMasterEm(): the own state is kept aside (saved* hold the shown one). */
    template <typename Cfg> inline bool showsMasterEmOf(const Cfg& cfg)
    {
        return showsMasterEm(cfg.syncMode, cfg.syncOverridePolicy, cfg.localOverride, cfg.masterEmShown);
    }

    /** @brief Own direct state to persist: the kept one while the slave shows the master's EM, else saved*. */
    template <typename Cfg> inline OwnState ownState(const Cfg& cfg)
    {
        return showsMasterEmOf(cfg) ? cfg.chainOwn : savedState(cfg);
    }

    /**
     * @brief Slave applies a telegram (not locked, no own EM, follows the master): entering a master EM keeps
     *        saved* aside, leaving it writes them back, so local commands in between do not stay stored.
     */
    template <typename Cfg> inline void noteMasterEm(Cfg& cfg, bool masterEm)
    {
        if (masterEm && !cfg.masterEmShown) cfg.chainOwn = savedState(cfg);
        else if (!masterEm && cfg.masterEmShown) restoreSaved(cfg, cfg.chainOwn);
        cfg.masterEmShown = masterEm;
    }

    /**
     * @brief Slave stops showing the master's EM outside a telegram: saved* get the kept state back, unless a
     *        local command took over under "Lokal hat Vorrang" (saved* hold that command).
     */
    template <typename Cfg> inline void endMasterEm(Cfg& cfg)
    {
        if (showsMasterEmOf(cfg)) restoreSaved(cfg, cfg.chainOwn);
        cfg.masterEmShown = false;
    }

    /**
     * @brief The slave's own EM started: it is the own state from now on (saved*, persisted as without a chain).
     *        A shown master EM state is remembered for the return after the own EM ("Letzter Zustand" shows it).
     * @param wasRunning an own EM ran already (EM to EM): keep what was remembered at its start
     */
    template <typename Cfg> inline void ownEmStarts(Cfg& cfg, bool wasRunning)
    {
        if (!wasRunning) cfg.masterEmBehindOwnEm = showsMasterEmOf(cfg);
        endMasterEm(cfg);
    }

    /**
     * @brief The slave's own EM ended with "Letzter Zustand" or "Aus", or a direct command replaced it: a master EM
     *        state remembered at its start is shown again, so saved* (own state) is kept aside as on a telegram.
     */
    template <typename Cfg> inline void ownEmEnds(Cfg& cfg)
    {
        if (!cfg.masterEmBehindOwnEm) return;
        cfg.masterEmBehindOwnEm = false;
        cfg.chainOwn = savedState(cfg);
        cfg.masterEmShown = true;
    }

    /** @brief Slave shows a state of the master's EM but got no telegram for longer than kFollowLostMs. */
    inline bool masterEmLost(bool masterEmShown, uint32_t lastRxMs, uint32_t now)
    {
        return masterEmShown && lastRxMs != 0 && (uint32_t)(now - lastRxMs) > kFollowLostMs;
    }

    /** @brief Cue brightness a slave renders at: the stored one while it follows the master, else 255. */
    inline uint8_t slaveCueBrightness(uint8_t syncMode, uint8_t overridePolicy, bool localOverride, uint8_t chainCueBri)
    {
        return followsMaster(syncMode, overridePolicy, localOverride) ? chainCueBri : 255;
    }

    /** @brief Slave master brightness: master intent x own global factor. */
    inline uint8_t masterBrightness(uint8_t intent, uint8_t global)
    {
        return (uint8_t)((uint16_t)intent * global / 255);
    }

    /** @brief Render brightness: master x cue / 255, rounded as in EffektManagerController::applyCue(). */
    inline uint8_t renderBrightness(uint8_t master, uint8_t cueBri)
    {
        return (uint8_t)(((uint16_t)master * cueBri + 127) / 255);
    }
} // namespace EffektketteSync

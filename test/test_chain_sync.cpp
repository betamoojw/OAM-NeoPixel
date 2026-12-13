// Host test of the Effektkette EM sync: master EM bytes, virtual band during an EM, slave cue follow and brightness.
// Built by test/Test-ChainSync.ps1 with the OFM sources EffektManager.cpp, Segment.cpp, VirtualStrip.cpp, EffectSolid.cpp.
#include "EffektketteSync.h"
#include "VirtualStripSlots.h"
#include "effects/EffectSolid.h"
#include "effects/EffectSimTime.h"
#include <cstdio>
#include <cstring>

uint32_t g_millis = 0;

static int failures = 0;
#define CHECK(e) do { if (!(e)) { std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #e); ++failures; } } while (0)

// Two distinct effects: effect 0 and every other number
Effect* EffectPool::getEffectOrSolid(uint8_t index)
{
    static EffectSolid solidA, solidB;
    return index == 0 ? &solidA : &solidB;
}

// EffectColumns::begin() links the white check of VirtualStrip; the test strips have no physical strip, so it is never called
LedProtocol PhysicalStrip::getProtocol() const
{
    return LedProtocol{};
}

// Segment::update() falls back to Solid for an effect without 1D support
Effect* EffectPool::getSolid()
{
    return EffectPool::getEffectOrSolid(0);
}

static void setupEms(EffektManagerData* data)
{
    for (uint8_t i = 0; i < EM_COUNT; ++i) data[i] = EffektManagerData{};
    auto& em1 = data[0];
    em1.header.enabled = 1;
    em1.header.cueCount = 3;
    em1.cues[0].effectId = 0;
    em1.cues[0].brightness = 200;
    em1.cues[0].primary = CueColor{10, 20, 30, 40, 0};
    em1.cues[1].effectId = 5;
    em1.cues[1].brightness = 128;
    em1.cues[1].primary = CueColor{1, 2, 3, 4, 0};
    em1.cues[1].secondary = CueColor{9, 8, 7, 6, 0};
    em1.cues[2].effectId = 5;
    em1.cues[2].brightness = 255;
    // EM 2: one cue that chains to EM 3 after 1 s
    auto& em2 = data[1];
    em2.header.enabled = 1;
    em2.header.cueCount = 1;
    em2.header.nextEmId = 3;
    em2.cues[0].durationSec = 1;
    em2.cues[0].brightness = 100;
    auto& em3 = data[2];
    em3.header.enabled = 1;
    em3.header.cueCount = 1;
    em3.cues[0].brightness = 50;
    // EM 4 configured but suspended in ETS, EM 5 inactive with cues
    data[3].header.enabled = 2;
    data[3].header.cueCount = 2;
    data[4].header.enabled = 0;
    data[4].header.cueCount = 2;
}

static void testMasterKeepsBand(EffektManagerData* data)
{
    VirtualStrip strip(10, ColorOrder::GRBW);
    Segment seg(&strip, 0, 9);
    seg.setVirtualBand(300, 0);
    EffektManagerController em;
    em.setKeepVirtualBand(true);

    uint8_t p[EffektketteSync::kPayloadLen];
    std::memset(p, 0xAA, sizeof(p));
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 0 && p[10] == 0 && p[11] == 0); // idle
    CHECK(em.cueBrightness() == 255);

    g_millis = 0;
    em.start(1, &seg, data);
    CHECK(em.isRunning());
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300 && seg.getVirtualOffset() == 0);
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 1 && p[10] == 1 && p[11] == 200);

    CHECK(em.triggerCue(2, &seg, data));
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 1 && p[10] == 2 && p[11] == 128);

    // Paused EM still reports its cue (the slave keeps following it)
    em.pause(&seg);
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 1 && p[10] == 2 && p[11] == 128);
    em.resume(&seg);

    em.stop(&seg, EM_STOP_LEAVE);
    CHECK(!em.isRunning());
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300 && seg.getVirtualOffset() == 0);
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 0 && p[10] == 0 && p[11] == 0);

    // EM 2 chains to EM 3 (start() inside tick): the band stays, the bytes name EM 3
    g_millis = 0;
    em.start(2, &seg, data);
    g_millis = 1000;
    em.tick(&seg, data);
    CHECK(em.activeEmId() == 3);
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300);
    EffektketteSync::writeEmState(em, p);
    CHECK(p[9] == 3 && p[10] == 1 && p[11] == 50);
    em.stop(&seg, EM_STOP_LEAVE);
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300);
}

static void testOwnEmPausesBand(EffektManagerData* data)
{
    // Default (slave or no chain role): the EM renders on the own LEDs, the band returns after stop
    VirtualStrip strip(10, ColorOrder::GRBW);
    Segment seg(&strip, 0, 9);
    seg.setVirtualBand(300, 100);
    EffektManagerController em;
    em.start(1, &seg, data);
    CHECK(!seg.isVirtualBand());
    em.stop(&seg, EM_STOP_LEAVE);
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300 && seg.getVirtualOffset() == 100);

    // Console turns the segment into a master while its EM runs: the paused band still returns
    em.start(1, &seg, data);
    CHECK(!seg.isVirtualBand());
    em.setKeepVirtualBand(true);
    em.stop(&seg, EM_STOP_LEAVE);
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300 && seg.getVirtualOffset() == 100);

    // Segment without a band: nothing to pause or restore
    Segment plain(&strip, 0, 9);
    EffektManagerController em2;
    em2.start(1, &plain, data);
    em2.stop(&plain, EM_STOP_LEAVE);
    CHECK(!plain.isVirtualBand());
}

static void testFollowCue(EffektManagerData* data)
{
    CHECK(EffektketteSync::followCue(data, 1, 1) == &data[0].cues[0]);
    CHECK(EffektketteSync::followCue(data, 1, 3) == &data[0].cues[2]);
    CHECK(EffektketteSync::followCue(data, 1, 4) == nullptr);  // beyond cueCount
    CHECK(EffektketteSync::followCue(data, 1, 0) == nullptr);
    CHECK(EffektketteSync::followCue(data, 1, 11) == nullptr); // beyond EM_CUE_COUNT
    CHECK(EffektketteSync::followCue(data, 1, 255) == nullptr);
    CHECK(EffektketteSync::followCue(data, 0, 1) == nullptr);
    CHECK(EffektketteSync::followCue(data, 17, 1) == nullptr); // beyond EM_COUNT
    CHECK(EffektketteSync::followCue(data, 255, 1) == nullptr);
    CHECK(EffektketteSync::followCue(data, 4, 1) == nullptr);  // suspended in ETS
    CHECK(EffektketteSync::followCue(data, 5, 1) == nullptr);  // inactive
    CHECK(EffektketteSync::followCue(data, 6, 1) == nullptr);  // never configured
    CHECK(EffektketteSync::followCue(nullptr, 1, 1) == nullptr);
    // A cue count above the array (corrupt data) does not reach past it
    data[5].header.enabled = 1;
    data[5].header.cueCount = 200;
    CHECK(EffektketteSync::followCue(data, 6, 10) == &data[5].cues[9]);
    CHECK(EffektketteSync::followCue(data, 6, 11) == nullptr);
    data[5] = EffektManagerData{};
}

static void testCueNeedsApply()
{
    Effect* a = EffectPool::getEffectOrSolid(0);
    Effect* b = EffectPool::getEffectOrSolid(5);
    CHECK(EffektketteSync::cueNeedsApply(0, 0, 1, 1, nullptr, a));     // first cue
    CHECK(!EffektketteSync::cueNeedsApply(1, 2, 1, 2, b, b));          // same cue: no restart
    CHECK(EffektketteSync::cueNeedsApply(1, 2, 1, 3, b, b));           // next cue, same effect
    CHECK(EffektketteSync::cueNeedsApply(1, 2, 2, 2, b, b));           // other EM, same cue number
    CHECK(EffektketteSync::cueNeedsApply(1, 2, 1, 2, a, b));           // local effect command
    CHECK(!EffektketteSync::cueNeedsApply(1, 2, 1, 2, nullptr, nullptr)); // cue without effect, unchanged
}

static void testSlaveFollow(EffektManagerData* data)
{
    // The slave applies the cue through its own controller, which does not run: its band stays
    VirtualStrip strip(10, ColorOrder::GRBW);
    Segment seg(&strip, 0, 9);
    seg.setVirtualBand(300, 100);
    EffektManagerController em;
    const EffektCue* cue = EffektketteSync::followCue(data, 1, 2);
    CHECK(cue != nullptr);
    if (!cue) return;
    em.applyCue(*cue, &seg);
    CHECK(!em.isRunning());
    CHECK(em.cueBrightness() == 255);
    CHECK(seg.isVirtualBand() && seg.getVirtualTotalLength() == 300 && seg.getVirtualOffset() == 100);
    CHECK(seg.getEffect() == EffectPool::getEffectOrSolid(5));
    CHECK(seg.getConfig().r() == 1 && seg.getConfig().g() == 2 && seg.getConfig().b() == 3 && seg.getConfig().ww() == 4);
    CHECK(seg.getConfig().r2() == 9 && seg.getConfig().ww2() == 6);
    // The next telegram with the same cue does not restart it
    CHECK(!EffektketteSync::cueNeedsApply(1, 2, 1, 2, seg.getEffect(), EffectPool::getEffectOrSolid(cue->effectId)));
}

static void testBrightness()
{
    using namespace EffektketteSync;
    CHECK(masterBrightness(255, 255) == 255);
    CHECK(masterBrightness(200, 128) == 100); // 25600 / 255 = 100.39
    CHECK(masterBrightness(0, 255) == 0);
    CHECK(masterBrightness(255, 0) == 0);
    for (unsigned m = 0; m <= 255; ++m) CHECK(renderBrightness((uint8_t)m, 255) == m); // no EM: unchanged
    CHECK(renderBrightness(255, 128) == 128);
    CHECK(renderBrightness(100, 128) == 50);  // 12927 / 255 = 50.69
    CHECK(renderBrightness(10, 200) == 8);    // 2127 / 255 = 8.34 (7.84 rounded up)
    CHECK(renderBrightness(0, 200) == 0);
    CHECK(renderBrightness(255, 0) == 0);
    // Same value as the master renders (EffektManagerController::applyCue)
    VirtualStrip strip(4, ColorOrder::GRB);
    Segment seg(&strip, 0, 3);
    seg.setMasterBrightness(180);
    EffektCue cue;
    cue.brightness = 77;
    EffektManagerController em;
    em.applyCue(cue, &seg);
    CHECK(seg.getBrightness() == renderBrightness(180, 77));
    seg.setMasterBrightness(10);
    cue.brightness = 200;
    em.applyCue(cue, &seg);
    CHECK(seg.getBrightness() == 8 && renderBrightness(10, 200) == 8);

    // 9-byte telegram of an older master, padded with 0: no EM, full cue brightness
    uint8_t p[kPayloadLen] = {1, 0, 128, 255, 0, 0, 0, 200, 0};
    CHECK(p[kEmByte] == 0 && cueBrightnessOf(p) == 255);
    p[kCueBriByte] = 33; // stray byte without an EM is ignored
    CHECK(cueBrightnessOf(p) == 255);
    p[kEmByte] = 1;
    p[kCueByte] = 2;
    CHECK(cueBrightnessOf(p) == 33);
    p[kCueBriByte] = 0; // a cue at brightness 0 stays dark
    CHECK(cueBrightnessOf(p) == 0);
}

static void testReadPayload()
{
    using namespace EffektketteSync;
    uint8_t out[kPayloadLen];
    uint8_t ko[14];
    for (uint8_t i = 0; i < 14; ++i) ko[i] = (uint8_t)(0xA0 + i);
    // Shorter than 9 bytes or no data: rejected, output untouched
    std::memset(out, 0x55, sizeof(out));
    CHECK(!readPayload(ko, 8, out));
    CHECK(!readPayload(nullptr, 14, out));
    for (uint8_t i = 0; i < kPayloadLen; ++i) CHECK(out[i] == 0x55);
    // 9 bytes of an older master: bytes 9-11 are 0 = no EM
    CHECK(readPayload(ko, 9, out));
    for (uint8_t i = 0; i < 9; ++i) CHECK(out[i] == 0xA0 + i);
    CHECK(out[kEmByte] == 0 && out[kCueByte] == 0 && out[kCueBriByte] == 0);
    CHECK(cueBrightnessOf(out) == 255);
    // 10 bytes: byte 9 taken, 10-11 padded
    CHECK(readPayload(ko, 10, out));
    CHECK(out[kEmByte] == 0xA9 && out[kCueByte] == 0 && out[kCueBriByte] == 0);
    // 12 bytes of a master without the effect time: bytes 12-13 are 0
    CHECK(readPayload(ko, 12, out));
    CHECK(out[11] == 0xAB && out[kTimeByte] == 0 && out[kTimeByte + 1] == 0);
    // Full 14-byte KO: all bytes, nothing past the buffer
    CHECK(readPayload(ko, 14, out));
    for (uint8_t i = 0; i < kPayloadLen; ++i) CHECK(out[i] == 0xA0 + i);
    CHECK(readPayload(ko, 255, out)); // length beyond the KO is clamped to the buffer
}

static void testFollowState()
{
    using namespace EffektketteSync;
    // followsMaster: slave (mode 2), not "Lokal hat Vorrang" after a local command
    CHECK(followsMaster(2, 0, false));
    CHECK(followsMaster(2, 0, true));   // policy 0: the master overrides a local command
    CHECK(followsMaster(2, 1, false));
    CHECK(!followsMaster(2, 1, true));  // policy 1 after a local command: local state
    CHECK(!followsMaster(1, 0, false)); // master
    CHECK(!followsMaster(0, 0, false)); // chain off
    // showsMasterEm: additionally the last applied telegram had a master EM
    CHECK(showsMasterEm(2, 0, false, true));
    CHECK(!showsMasterEm(2, 0, false, false));
    CHECK(!showsMasterEm(2, 1, true, true));
    CHECK(!showsMasterEm(1, 0, false, true));
    // Render brightness outside the receive path (global brightness, local ON, brightness KO)
    CHECK(slaveCueBrightness(2, 0, false, 64) == 64);
    CHECK(slaveCueBrightness(2, 1, true, 64) == 255);
    CHECK(slaveCueBrightness(1, 0, false, 64) == 255);
    CHECK(slaveCueBrightness(0, 0, false, 64) == 255);
    // Master EM state ends when the master is silent longer than 10 s (also across the millis() wrap)
    CHECK(!masterEmLost(true, 1000, 11000));         // exactly 10 s: still following
    CHECK(masterEmLost(true, 1000, 11001));
    CHECK(!masterEmLost(false, 1000, 50000));        // no master EM state shown
    CHECK(!masterEmLost(true, 0, 50000));            // no telegram since boot
    CHECK(!masterEmLost(true, 0xFFFFF000u, 0xFFFFF100u)); // 256 ms before the wrap (lastRx + 10 s overflows)
    CHECK(!masterEmLost(true, 0xFFFFF000u, 0x00001000u)); // 8192 ms across the wrap
    CHECK(masterEmLost(true, 0xFFFFF000u, 0x00002000u));  // 12288 ms across the wrap
    // Global brightness 200 on a slave that follows a cue at 64 (intent 255): 200 x 64 / 255 = 50.2 -> 50
    CHECK(renderBrightness(masterBrightness(255, 200), slaveCueBrightness(2, 0, false, 64)) == 50);
    // Not following: render = master
    CHECK(renderBrightness(masterBrightness(255, 200), slaveCueBrightness(0, 0, false, 64)) == 200);
}

/// Segment config fields the own-state helpers read and write (as NeoPixelBusModule::SegmentConfig)
struct MockCfg
{
    uint8_t syncMode = 2, syncOverridePolicy = 0;
    bool localOverride = false, masterEmShown = false, masterEmBehindOwnEm = false;
    EffektketteSync::OwnState chainOwn = {};
    bool savedValid = false;
    uint8_t savedR = 0, savedG = 0, savedB = 0, savedWW = 0, savedCW = 0;
    uint16_t savedKelvin = 0;
    uint8_t savedSecondaryR = 0, savedSecondaryG = 0, savedSecondaryB = 0, savedSecondaryWW = 0, savedSecondaryCW = 0;
    bool savedEffectValid = false;
    uint8_t savedEffectType = 0;
    bool savedLastWasEffect = false;
    uint8_t savedSceneNumber = 0;
};

static bool sameOwn(const EffektketteSync::OwnState& a, const EffektketteSync::OwnState& b)
{
    return a.valid == b.valid && a.r == b.r && a.g == b.g && a.b == b.b && a.ww == b.ww && a.cw == b.cw &&
           a.kelvin == b.kelvin && a.r2 == b.r2 && a.g2 == b.g2 && a.b2 == b.b2 && a.ww2 == b.ww2 && a.cw2 == b.cw2 &&
           a.effectValid == b.effectValid && a.effectType == b.effectType && a.lastWasEffect == b.lastWasEffect &&
           a.scene == b.scene;
}

/// Distinct value per field (base + index), so a field copied to the wrong place or not at all shows
static EffektketteSync::OwnState ownPattern(uint8_t base, bool flags)
{
    EffektketteSync::OwnState s;
    s.valid = flags;
    s.r = base + 1; s.g = base + 2; s.b = base + 3; s.ww = base + 4; s.cw = base + 5;
    s.kelvin = (uint16_t)(2700 + base);
    s.r2 = base + 6; s.g2 = base + 7; s.b2 = base + 8; s.ww2 = base + 9; s.cw2 = base + 10;
    s.effectValid = flags;
    s.effectType = base + 11;
    s.lastWasEffect = !flags;
    s.scene = base + 12;
    return s;
}

static void testOwnState()
{
    using namespace EffektketteSync;
    const OwnState a = ownPattern(10, true);
    const OwnState b = ownPattern(100, false);

    // Round trip of every field
    {
        MockCfg c;
        restoreSaved(c, a);
        CHECK(sameOwn(savedState(c), a));
        CHECK(c.savedR == 11 && c.savedCW == 15 && c.savedKelvin == 2710 && c.savedSecondaryR == 16 &&
              c.savedSecondaryCW == 20 && c.savedEffectType == 21 && c.savedSceneNumber == 22);
        restoreSaved(c, b);
        CHECK(sameOwn(savedState(c), b));
    }

    // Policy 0: a local command during the master EM lasts until the master EM ends
    {
        MockCfg c;
        restoreSaved(c, a);
        CHECK(sameOwn(ownState(c), a));    // not showing: saved*
        noteMasterEm(c, true);             // master EM starts
        CHECK(c.masterEmShown && sameOwn(c.chainOwn, a));
        restoreSaved(c, b);                // local command (policy 0) writes saved*
        c.localOverride = true;
        CHECK(sameOwn(ownState(c), a));    // persisted: the own state
        noteMasterEm(c, true);             // next telegram, same EM: the kept state stays
        CHECK(sameOwn(c.chainOwn, a) && sameOwn(savedState(c), b));
        noteMasterEm(c, false);            // master EM ended
        CHECK(!c.masterEmShown && sameOwn(savedState(c), a));
        noteMasterEm(c, false);            // no EM, nothing kept: saved* untouched
        CHECK(sameOwn(savedState(c), a));
    }

    // Master silent / slave mode left: endMasterEm restores the own state
    {
        MockCfg c;
        restoreSaved(c, a);
        noteMasterEm(c, true);
        restoreSaved(c, b);
        endMasterEm(c);
        CHECK(!c.masterEmShown && sameOwn(savedState(c), a));
        restoreSaved(c, b);
        endMasterEm(c);                    // no master EM shown: saved* untouched
        CHECK(sameOwn(savedState(c), b));
    }

    // "Lokal hat Vorrang": the local command took over, saved* keep it
    {
        MockCfg c;
        c.syncOverridePolicy = 1;
        restoreSaved(c, a);
        noteMasterEm(c, true);
        restoreSaved(c, b);
        c.localOverride = true;
        CHECK(sameOwn(ownState(c), b));    // persisted: the local command
        endMasterEm(c);
        CHECK(!c.masterEmShown && sameOwn(savedState(c), b));
    }

    // Policy 1 without a local command: follows, so the own state comes back
    {
        MockCfg c;
        c.syncOverridePolicy = 1;
        restoreSaved(c, a);
        noteMasterEm(c, true);
        restoreSaved(c, b);
        endMasterEm(c);
        CHECK(sameOwn(savedState(c), a));
    }

    // Own EM over a master EM state: saved* = own state again (persisted as without a chain); its end shows the
    // master EM state again and keeps the own state aside
    {
        MockCfg c;
        restoreSaved(c, a);
        noteMasterEm(c, true);
        restoreSaved(c, b);                // local command (policy 0)
        ownEmStarts(c, false);
        CHECK(!c.masterEmShown && c.masterEmBehindOwnEm && !showsMasterEmOf(c));
        CHECK(sameOwn(savedState(c), a) && sameOwn(ownState(c), a));
        c.savedSceneNumber = 0;            // the EM start clears the scene marker: persisted
        CHECK(ownState(c).scene == 0);
        ownEmStarts(c, true);              // EM to EM: still remembered
        CHECK(c.masterEmBehindOwnEm && c.savedSceneNumber == 0);
        c.savedSceneNumber = 7;            // EM-action scene marker of the own EM
        ownEmEnds(c);                      // "Letzter Zustand": master EM state shown again
        CHECK(c.masterEmShown && !c.masterEmBehindOwnEm && c.chainOwn.scene == 7 && c.chainOwn.r == a.r);
        restoreSaved(c, b);                // local command after the own EM (policy 0): not persisted
        CHECK(ownState(c).scene == 7 && ownState(c).r == a.r);
        noteMasterEm(c, true);             // next telegram: the kept state stays
        CHECK(c.chainOwn.scene == 7 && sameOwn(savedState(c), b));
        endMasterEm(c);                    // master silent: own state back
        CHECK(c.savedSceneNumber == 7 && c.savedR == a.r);
        ownEmEnds(c);                      // nothing remembered: no change
        CHECK(!c.masterEmShown);
    }

    // Own EM without a master EM state, and under "Lokal hat Vorrang" after the local start command
    {
        MockCfg c;
        restoreSaved(c, b);
        ownEmStarts(c, false);
        CHECK(!c.masterEmBehindOwnEm && !c.masterEmShown && sameOwn(savedState(c), b));
        ownEmEnds(c);
        CHECK(!c.masterEmShown);
        MockCfg d;
        d.syncOverridePolicy = 1;
        restoreSaved(d, a);
        noteMasterEm(d, true);
        restoreSaved(d, b);
        d.localOverride = true;
        ownEmStarts(d, false);
        CHECK(!d.masterEmBehindOwnEm && !d.masterEmShown && sameOwn(savedState(d), b));
    }
}

// A command on the master: power bit, brightness, EM byte; without an EM also bytes 1-8. Heartbeat and cue progress: none.
static void testMasterCommandChanged()
{
    using namespace EffektketteSync;
    uint8_t a[kPayloadLen] = {0x01, 3, 50, 10, 20, 30, 40, 200, 0, 0, 0, 0};
    uint8_t b[kPayloadLen];
    CHECK(!masterCommandChanged(nullptr, a)); // first telegram after a restart: nothing to compare
    memcpy(b, a, sizeof(a));
    CHECK(!masterCommandChanged(a, b)); // heartbeat
    b[0] = 0x00;
    CHECK(masterCommandChanged(a, b)); // power off
    memcpy(b, a, sizeof(a));
    b[0] = 0x03;
    CHECK(!masterCommandChanged(a, b)); // only bit 0 is power
    memcpy(b, a, sizeof(a));
    b[7] = 199;
    CHECK(masterCommandChanged(a, b)); // brightness
    for (uint8_t i : {1, 2, 3, 4, 5, 6, 8})
    {
        memcpy(b, a, sizeof(a));
        b[i] ^= 0x01;
        CHECK(masterCommandChanged(a, b)); // effect, speed, colour, CW without an EM
    }
    // EM 1 cue 2 running: cue progress changes effect, colour, cue and cue brightness - no command
    uint8_t e1[kPayloadLen] = {0x01, 5, 80, 1, 2, 3, 4, 200, 0, 1, 2, 128};
    uint8_t e2[kPayloadLen] = {0x01, 7, 90, 9, 8, 7, 6, 200, 5, 1, 3, 255};
    CHECK(!masterCommandChanged(e1, e2));
    e2[7] = 100;
    CHECK(masterCommandChanged(e1, e2)); // brightness during the EM
    memcpy(e2, e1, sizeof(e1));
    e2[0] = 0x00;
    CHECK(masterCommandChanged(e1, e2)); // power during the EM
    memcpy(e2, e1, sizeof(e1));
    e2[kEmByte] = 2;
    CHECK(masterCommandChanged(e1, e2)); // EM to EM
    e2[kEmByte] = 0;
    CHECK(masterCommandChanged(e1, e2)); // EM ends
    CHECK(masterCommandChanged(a, e1));  // EM starts
    // The effect time (flags bits 1-2, bytes 12-13) is no command
    memcpy(b, a, sizeof(a));
    writeEffectTime(123456, false, b);
    CHECK(!masterCommandChanged(a, b));
}

// Effect time in the telegram: master words, slave follow; expected values worked out by hand
static void testEffectTimeWords()
{
    using namespace EffektketteSync;
    uint8_t a[kPayloadLen] = {0x01, 3, 50, 10, 20, 30, 40, 200, 0, 0, 0, 0, 0, 0};
    uint8_t b[kPayloadLen];
    // The time is no state change; power and bytes 1-11 are
    memcpy(b, a, sizeof(a));
    writeEffectTime(0x00012345, false, b);
    CHECK(b[0] == (kFlagPower | kFlagTime) && b[kTimeByte] == 0x23 && b[kTimeByte + 1] == 0x45);
    CHECK(!stateChanged(a, b));
    // High word 0x0001; bits 14-15 of 0x1E345 (= 123717, 123717 / 16384 = 7, 7 & 3 = 3) in byte 0 bits 3-4
    writeEffectTime(0x0001E345, true, b);
    CHECK(b[0] == 0x1F && b[kTimeByte] == 0x00 && b[kTimeByte + 1] == 0x01);
    CHECK(!stateChanged(a, b));
    CHECK(!masterCommandChanged(a, b));
    b[0] = 0x1E; // power off, time flags set
    CHECK(stateChanged(a, b));
    for (uint8_t i = 1; i < kStateLen; ++i)
    {
        memcpy(b, a, sizeof(a));
        b[i] ^= 0x01;
        CHECK(stateChanged(a, b));
    }
    // Pause bit (EM pause of the master): a state change, no command; the time words keep it
    memcpy(b, a, sizeof(a));
    b[0] |= kFlagPaused;
    CHECK(stateChanged(a, b) && !masterCommandChanged(a, b)); // sent at once, no command for "Lokal hat Vorrang"
    writeEffectTime(0x0001E345, true, b);
    CHECK(b[0] == (0x1F | kFlagPaused));
    writeEffectTime(0x0001E345, false, b);
    CHECK(b[0] == (kFlagPower | kFlagTime | kFlagPaused));
    // Slave pause: follows the master on a shown segment, resumes only what the chain paused
    CHECK(chainPauseAction(true, true, false, false) == ChainPause::Pause);
    CHECK(chainPauseAction(true, true, true, true) == ChainPause::Keep);   // paused already
    CHECK(chainPauseAction(true, false, true, false) == ChainPause::Keep); // off: stays off
    CHECK(chainPauseAction(false, true, true, true) == ChainPause::Resume);
    CHECK(chainPauseAction(false, true, true, false) == ChainPause::Keep); // paused otherwise: not the chain's
    CHECK(chainPauseAction(false, false, true, true) == ChainPause::Keep); // off meanwhile
    CHECK(chainPauseAction(false, true, false, true) == ChainPause::Keep); // resumed meanwhile
    // Flags and overlap bits of an earlier high word are cleared
    memcpy(b, a, sizeof(a));
    writeEffectTime(0x0005E000, true, b);
    writeEffectTime(0x0005E000, false, b);
    CHECK(b[0] == (kFlagPower | kFlagTime) && b[kTimeByte] == 0xE0 && b[kTimeByte + 1] == 0x00);

    // Slave: no time (older master) leaves the own time
    CHECK(followEffectTime(a, 777) == 777);
    // Low word within the deadband (79 ms) keeps the own time, 80 ms shifts it
    writeEffectTime(10000 + 79, false, b);
    CHECK(followEffectTime(b, 10000) == 10000);
    writeEffectTime(10000 - 79, false, b);
    CHECK(followEffectTime(b, 10000) == 10000);
    writeEffectTime(10000 + 80, false, b);
    CHECK(followEffectTime(b, 10000) == 10080);
    writeEffectTime(10000 - 80, false, b);
    CHECK(followEffectTime(b, 10000) == 9920);
    // Across the wrap of the low word: 0x0001FF00 to the master's 0x00020100 is +512 ms
    writeEffectTime(0x00020100, false, b);
    CHECK(followEffectTime(b, 0x0001FF00) == 0x00020100);
    // ... and back: -512 ms
    writeEffectTime(0x0001FF00, false, b);
    CHECK(followEffectTime(b, 0x00020100) == 0x0001FF00);
    // High word: bits 14-31 of the master, bits 0-15 the own ones
    writeEffectTime(0x0036E000, true, b); // base 0x0036C000
    CHECK(followEffectTime(b, 0x0000E010) == 0x0036E010); // slave 16 ms ahead: +0x2010
    CHECK(followEffectTime(b, 0x0036E010) == 0x0036E010); // aligned: unchanged
    writeEffectTime(0x0036C010, true, b);                // base 0x0036C000
    CHECK(followEffectTime(b, 0x0000BFF0) == 0x0036BFF0); // slave 32 ms behind, below bit 14 of the master: -16
    writeEffectTime(0x00370010, true, b);                // base 0x00370000, bits 14-15 = 0
    CHECK(followEffectTime(b, 0x0000FFF0) == 0x0036FFF0); // slave 32 ms behind across the 16-bit wrap: -16
    writeEffectTime(0x0036FFF0, true, b);                // base 0x0036C000
    CHECK(followEffectTime(b, 0x00000010) == 0x00370010); // slave 32 ms ahead across the wrap: +0x4010
    writeEffectTime(0xFFFFC000, true, b);                // base 0xFFFFC000
    CHECK(followEffectTime(b, 0x00000010) == 0x00000010); // 32-bit wrap: 0x10 - 0xC000 = +0x4010
}

/** @brief Solid at the effect time rate 255 (speed-scaled effects) */
class FastSolid : public EffectSolid
{
  public:
    uint8_t timeScale(const Segment*) const override { return 255; }
};

// Segment effect time: rate, stall clamp, pause, reset with the effect
static void testSegmentEffectTime()
{
    static EffectSolid solid;
    static EffectSolid other;
    static FastSolid fast;
    VirtualStrip strip(10, ColorOrder::GRB);
    Segment seg(&strip, 0, 9);
    seg.setEffect(&solid, true);
    CHECK(seg.getEffectTime() == 0);
    for (int i = 0; i < 50; ++i) seg.update(20);
    CHECK(seg.getEffectTime() == 1000); // rate 128 = real time
    seg.update(5000);
    CHECK(seg.getEffectTime() == 2000); // a stall advances at most 1000 ms
    seg.stop();
    seg.update(20);
    CHECK(seg.getEffectTime() == 2000); // paused: the time stands
    seg.resume();
    seg.setEffect(&solid, false);
    CHECK(seg.getEffectTime() == 2000); // the same effect again keeps its time
    seg.setEffect(&other, false);
    CHECK(seg.getEffectTime() == 0); // another effect starts at 0
    seg.setEffectTime(500);
    seg.setEffect(&other, true);
    CHECK(seg.getEffectTime() == 0); // defaults reset the state and the time
    seg.setEffect(&fast, true);
    for (int i = 0; i < 128; ++i) seg.update(1);
    CHECK(seg.getEffectTime() == 255); // 128 ms at rate 255: 128 x 255 / 128
    seg.update(1);
    CHECK(seg.getEffectTime() == 256); // no remainder before; 1 ms at rate 255 = 1 + 127/128 ms
}

/** @brief Solid at a settable effect time rate */
class RateSolid : public EffectSolid
{
  public:
    uint8_t rate = 128;
    uint8_t timeScale(const Segment*) const override { return rate; }
};

/**
 * @brief Master and slave segment with the telegram in between: heartbeat 3 s (60 frames of 50 ms), arrival with the
 *        next frame, the slave at slaveStart.
 * @return frame from which the gap stays within the bound up to the end of the 60 s, -1 = never
 */
static int chainAlignedFrom(uint32_t masterStart, uint32_t slaveStart, uint8_t rate, bool highFirst)
{
    using namespace EffektketteSync;
    static RateSolid me, se;
    me.rate = rate;
    se.rate = rate;
    VirtualStrip ms(10, ColorOrder::GRB), ss(10, ColorOrder::GRB);
    Segment master(&ms, 0, 9), slave(&ss, 0, 9);
    master.setEffect(&me, true);
    slave.setEffect(&se, true);
    master.setEffectTime(masterStart);
    slave.setEffectTime(slaveStart);
    bool high = highFirst;
    uint32_t last = 0;
    uint8_t pending[kPayloadLen] = {};
    int pendingAt = -1, alignedFrom = -1;
    // Gap after a shift: one frame of master time (50 x rate / 128, rounded up) + 1 for the remainder setEffectTime
    // drops; without a shift the deadband keeps up to 79 ms either way
    const int32_t latency = (50 * rate + 127) / 128 + 1;
    const int32_t upper = latency > kTimeDeadbandMs - 1 ? latency : kTimeDeadbandMs - 1;
    for (int frame = 0; frame < 20 * 60; ++frame)
    {
        master.update(50);
        slave.update(50);
        if (frame % 60 == 0)
        {
            uint8_t p[kPayloadLen] = {0x01};
            writeMasterTime(master.getEffectTime(), true, 0, high, last, p);
            memcpy(pending, p, sizeof(p));
            pendingAt = frame + 1;
        }
        if (frame == pendingAt)
        {
            const uint32_t t = followEffectTime(pending, slave.getEffectTime());
            if (t != slave.getEffectTime()) slave.setEffectTime(t);
        }
        const int32_t gap = static_cast<int32_t>(master.getEffectTime() - slave.getEffectTime());
        const bool within = gap > -kTimeDeadbandMs && gap <= upper;
        if (!within) alignedFrom = -1;
        else if (alignedFrom < 0) alignedFrom = frame;
    }
    return alignedFrom;
}

/**
 * @brief Master without time for pauseFrames (off while the slave runs on), slave aligned; heartbeat every
 *        60 frames of 50 ms, phase = frame of the first heartbeat, pause from frame pauseAt.
 * @return time jumps of the slave after the resume, -1 = not aligned at the end
 */
static int chainJumpsAfterPause(uint8_t rate, int pauseFrames, int phase, uint32_t masterStart = 0x00365000,
                                int pauseAt = 600)
{
    using namespace EffektketteSync;
    static RateSolid me, se;
    me.rate = rate;
    se.rate = rate;
    VirtualStrip ms(10, ColorOrder::GRB), ss(10, ColorOrder::GRB);
    Segment master(&ms, 0, 9), slave(&ss, 0, 9);
    master.setEffect(&me, true);
    slave.setEffect(&se, true);
    master.setEffectTime(masterStart);
    slave.setEffectTime(masterStart);
    bool high = false;
    uint32_t last = 0;
    uint8_t pending[kPayloadLen] = {};
    int pendingAt = -1, jumps = 0;
    const int resumeAt = pauseAt + pauseFrames, end = resumeAt + 600;
    for (int frame = 0; frame < end; ++frame)
    {
        if (frame == pauseAt) master.stop();
        if (frame == resumeAt) master.resume();
        master.update(50);
        slave.update(50);
        if (frame % 60 == phase)
        {
            uint8_t p[kPayloadLen] = {0x01};
            // the stopped master stands for one that is off (no time); a paused visible master sends its standing time
            writeMasterTime(master.getEffectTime(), !master.isPaused(), 0, high, last, p);
            memcpy(pending, p, sizeof(p));
            pendingAt = frame + 1;
        }
        if (frame == pendingAt)
        {
            const uint32_t t = followEffectTime(pending, slave.getEffectTime());
            if (t != slave.getEffectTime())
            {
                slave.setEffectTime(t);
                if (frame > resumeAt) ++jumps;
            }
        }
    }
    const int32_t gap = static_cast<int32_t>(master.getEffectTime() - slave.getEffectTime());
    const int32_t latency = (50 * rate + 127) / 128 + 1;
    return (gap > -kTimeDeadbandMs && gap <= (latency > kTimeDeadbandMs - 1 ? latency : kTimeDeadbandMs - 1)) ? jumps : -1;
}

// Convergence over the rate (speed 1, 128, 255), the master and slave time and the word that goes first
static void testChainEffectTime()
{
    using namespace EffektketteSync;
    // Master one hour in at rate 128: 3600050 = 0x36EEB2 at frame 0; low word first, shift -4530 at frame 1;
    // high word of 0x36FA6A at frame 61 sets bits 16-31: aligned with the second telegram
    CHECK(chainAlignedFrom(3600000, 0, 128, false) == 61);
    // Worst case: high word first with bits 0-15 of the slave far off (wrong carry), low word, high word again
    static const uint8_t rates[3] = {1, 128, 255};
    static const uint32_t slaves[5] = {0, 0x00004000, 0x00008000, 0x0000C000, 0x12345678};
    for (uint8_t r = 0; r < 3; ++r)
        for (int i = 0; i < 72; ++i)
            for (uint8_t sl = 0; sl < 5; ++sl)
                for (int first = 0; first < 2; ++first)
                {
                    const uint32_t start = (i < 70) ? 0x00360000u + static_cast<uint32_t>(i) * 937u : 0xFFFFF000u + (i - 70) * 0x800u;
                    const int from = chainAlignedFrom(start, slaves[sl], rates[r], first != 0);
                    CHECK(from >= 0 && from <= 121);
                }
    // A replaced telegram that never reached the bus: its word goes again
    uint8_t p[kPayloadLen] = {0x01};
    bool high = false;
    uint32_t last = 0;
    writeMasterTime(0x00365000, true, 0, high, last, p);                                      // low word, high next
    CHECK(high && !(p[0] & kFlagTimeHigh));
    writeMasterTime(0x00365000, true, kFlagPower | kFlagTime, high, last, p);                 // low word not sent: again
    CHECK(high && (p[0] & kFlagTime) && !(p[0] & kFlagTimeHigh));
    writeMasterTime(0x00365000, true, 0, high, last, p);                                      // high word, low next
    CHECK(!high && (p[0] & kFlagTimeHigh));
    writeMasterTime(0x00365000, true, kFlagPower | kFlagTime | kFlagTimeHigh, high, last, p); // high again
    CHECK(!high && (p[0] & kFlagTimeHigh));
    uint8_t q[kPayloadLen] = {0x01};
    high = true;
    writeMasterTime(0x00365000, false, 0, high, last, q);                                     // paused: no time, low next
    CHECK(!high && q[0] == 0x01 && q[kTimeByte] == 0 && q[kTimeByte + 1] == 0);
    // After a pause the slave is ahead by its length plus its gap before (deadband up to 79 ms, latency one frame):
    // one jump while that stays <= 32767 ms effect time, else two, never more.
    // Rate 128: 650 frames = 32500 + 79 + 50 = 32629; 660 frames = 33000 - 79 + 50 = 32971.
    // Rate 255 (99.6 ms per frame, gap up to 101): 325 frames = 32373 + 79 + 100 = 32552; 335 = 33367 - 101 + 99 = 33365.
    for (int phase = 0; phase < 60; phase += 7)
    {
        for (int pause = 2; pause <= 650; pause += 13) CHECK(chainJumpsAfterPause(128, pause, phase) == 1);
        CHECK(chainJumpsAfterPause(128, 650, phase) == 1);
        CHECK(chainJumpsAfterPause(128, 660, phase) == 2);
        for (int pause = 660; pause <= 6000; pause += 97)
        {
            const int jumps = chainJumpsAfterPause(128, pause, phase);
            CHECK(jumps >= 1 && jumps <= 2);
        }
        CHECK(chainJumpsAfterPause(255, 325, phase) == 1);
        CHECK(chainJumpsAfterPause(255, 335, phase) == 2);
        CHECK(chainJumpsAfterPause(1, 6000, phase) == 1); // 300 s at rate 1 = 2343 ms effect time
        // Master paused at 0x0036F3F4 (bits 0-13 = 13300); up to 3000 ms run after the resume before its first
        // telegram keep bits 0-13 <= 16300. A high word first would carry wrong once 13300 + x + 50 (latency) + P
        // > 32767; x >= 50 (one update), so for every phase from 388 frames (19.4 s) on; the low word goes first.
        // Pause at frame 600 (start 0x0036F3F4 - 30000 = 0x00367EC4) follows 10 telegrams, at frame 660
        // (start - 33000 = 0x0036730C) 11: both word parities
        for (int pause = 340; pause <= 650; pause += 3)
        {
            CHECK(chainJumpsAfterPause(128, pause, phase, 0x00367EC4, 600) == 1);
            CHECK(chainJumpsAfterPause(128, pause, phase, 0x0036730C, 660) == 1);
        }
    }
}

/** @brief Effect time that stops at 2^31 ms, as Sonnenaufgang does in its sunrise and sunset sequence */
class StopAtHalfRange : public EffectSolid
{
  public:
    uint8_t timeScale(const Segment* segment) const override { return segment->getEffectTime() >= 0x80000000u ? 0 : 128; }
};

/**
 * @brief Master and slave aligned at start; the master sends at frame 0 (word highBefore), starts its effect again
 *        (time 0) at frame 30 and sends at once, then every 60 frames; arrival with the next frame.
 * @param maxSlaveTime out: highest slave time from the restart on
 * @return frame from which the gap stays within the bound up to the end of the 30 s, -1 = never
 */
static int chainAlignedAfterRestart(uint32_t start, bool highBefore, bool stopAtHalfRange, uint32_t& maxSlaveTime)
{
    using namespace EffektketteSync;
    static RateSolid me, se;
    static StopAtHalfRange ms2, ss2;
    me.rate = se.rate = 128;
    VirtualStrip ms(10, ColorOrder::GRB), ss(10, ColorOrder::GRB);
    Segment master(&ms, 0, 9), slave(&ss, 0, 9);
    master.setEffect(stopAtHalfRange ? static_cast<Effect*>(&ms2) : &me, true);
    slave.setEffect(stopAtHalfRange ? static_cast<Effect*>(&ss2) : &se, true);
    master.setEffectTime(start);
    slave.setEffectTime(start);
    bool high = highBefore;
    uint32_t last = 0;
    uint8_t pending[kPayloadLen] = {};
    int pendingAt = -1, alignedFrom = -1;
    const int restartAt = 30;
    maxSlaveTime = 0;
    for (int frame = 0; frame < 630; ++frame)
    {
        if (frame == restartAt) master.resetEffectState();
        master.update(50);
        slave.update(50);
        if (frame == 0 || (frame >= restartAt && (frame - restartAt) % 60 == 0))
        {
            uint8_t p[kPayloadLen] = {0x01};
            writeMasterTime(master.getEffectTime(), true, 0, high, last, p);
            memcpy(pending, p, sizeof(p));
            pendingAt = frame + 1;
        }
        if (frame == pendingAt)
        {
            const uint32_t t = followEffectTime(pending, slave.getEffectTime());
            if (t != slave.getEffectTime()) slave.setEffectTime(t);
        }
        if (frame < restartAt) continue;
        if (slave.getEffectTime() > maxSlaveTime) maxSlaveTime = slave.getEffectTime();
        const int32_t gap = static_cast<int32_t>(master.getEffectTime() - slave.getEffectTime());
        const bool within = gap > -kTimeDeadbandMs && gap <= 51; // one frame + 1 after a shift
        if (!within) alignedFrom = -1;
        else if (alignedFrom < 0) alignedFrom = frame;
    }
    return alignedFrom;
}

// Effect started again on the master (time back to 0): the low word goes first, so the slave is aligned with the
// second telegram after the restart (arrival at frame 91), with the first one (frame 31) when it was at most 32768 ms
// ahead. The low word moves it by at most 32768 ms; a high word first would set a slave whose time modulo 65536 is
// 32768 or more to just below 2^32 (where Sonnenaufgang stops). A stopping slave at 2^31 or up to 32 s below stays at or above
// 2^31 after the low word and needs the high word: third telegram (arrival at frame 151)
static void testChainEffectRestart()
{
    // 32000: the slave's low word at the restart (33600) lies in [32768, 32768 + 3050), where a slave stopped just
    // below 2^32 by a high word first would need the fourth telegram
    static const uint32_t starts[8] = {10000, 32000, 40000, 100000, 3600000, 0x0036F3F4, 0x7FFFF000, 0x80000100};
    for (uint8_t i = 0; i < 8; ++i)
        for (int before = 0; before < 2; ++before)
            for (int stops = 0; stops < 2; ++stops)
            {
                uint32_t maxSlave = 0;
                const int from = chainAlignedAfterRestart(starts[i], before != 0, stops != 0, maxSlave);
                const bool nearHalfRange = stops != 0 && starts[i] >= 0x7FFF8000u;
                CHECK(from >= 30 && from <= (nearHalfRange ? 151 : starts[i] + 1550 <= 32768 ? 31 : 91));
                // 32 updates to the first arrival (1600), a shift below 32768, 60 updates to the next telegram (3000)
                CHECK(starts[i] >= 0x80000000u || maxSlave <= starts[i] + 1600 + 32767 + 3000);
            }
    // The low word after a restart also when the word before was low: the restart forces it, not the alternation
    uint8_t p[EffektketteSync::kPayloadLen] = {0x01};
    bool high = true;
    uint32_t last = 100000;
    EffektketteSync::writeMasterTime(5, true, 0, high, last, p);
    CHECK(!(p[0] & EffektketteSync::kFlagTimeHigh) && high && last == 5);
    // A pending high word that a restart replaces goes as a low word
    high = true;
    last = 100000;
    EffektketteSync::writeMasterTime(5, true, EffektketteSync::kFlagPower | EffektketteSync::kFlagTime |
                                                  EffektketteSync::kFlagTimeHigh, high, last, p);
    CHECK(!(p[0] & EffektketteSync::kFlagTimeHigh) && high);
    // The wrap of the time at 2^32 is no restart: the high word stays in turn
    high = true;
    last = 0xFFFFF000u;
    EffektketteSync::writeMasterTime(0x00000400u, true, 0, high, last, p);
    CHECK((p[0] & EffektketteSync::kFlagTimeHigh) && !high && last == 0x00000400u);
}

// Column slots of the virtual strip; expected values worked out by hand
static void testColumnSlots()
{
    using namespace VirtualStripSlots;
    const uint16_t garden[3] = {300, 260, 240};
    CHECK(slotLength(Off, 300, garden, 3) == 0);
    CHECK(slotLength(3, 300, garden, 3) == 0); // unknown alignment
    CHECK(slotLength(AlignEnd, 0, garden, 3) == 300);   // 0 = longest strip
    CHECK(slotLength(AlignStart, 310, garden, 3) == 310);
    CHECK(slotLength(AlignEnd, 299, garden, 3) == 0);   // strip 1 longer than the slot
    CHECK(slotLength(AlignEnd, 300, garden, 0) == 0);   // no strip
    const uint16_t zero[2] = {0, 0};
    CHECK(slotLength(AlignEnd, 0, zero, 2) == 0);       // longest 0
    const uint16_t one[1] = {10};
    CHECK(slotLength(AlignStart, 8191, one, 1) == 8191);
    CHECK(slotLength(AlignStart, 8192, one, 1) == 0);   // above kMaxSlotLength
    const uint16_t eight[8] = {100, 100, 100, 100, 100, 100, 100, 100};
    CHECK(slotLength(AlignEnd, 2047, eight, 8) == 2047); // 8 x 2047 = 16376 <= 16383
    CHECK(slotLength(AlignEnd, 2048, eight, 8) == 0);    // 8 x 2048 = 16384 > 16383 (segment end limit)
    CHECK(slotLength(AlignEnd, 8191, eight, 8) == 0);    // 65528 LEDs: no longer allowed
    const uint16_t two[2] = {100, 100};
    CHECK(slotLength(AlignStart, 8191, two, 2) == 8191); // 2 x 8191 = 16382
    const uint16_t wintergarten[8] = {300, 300, 300, 300, 300, 280, 260, 240};
    CHECK(slotLength(AlignEnd, 0, wintergarten, 8) == 300); // layout 8 x 300 = 2400
    CHECK(slotLength(AlignEnd, 250, wintergarten, 8) == 0); // 300 > 250
    const uint16_t withEmpty[3] = {300, 0, 280};
    CHECK(slotLength(AlignStart, 0, withEmpty, 3) == 300); // a strip without LEDs keeps its slot: layout 900
    // Slot 0..2 of 300: 300 LEDs at 0; 260 at the end of slot 1 (300 + 40); 240 at the end of slot 2 (600 + 60)
    CHECK(slotStart(0, 300, 300, AlignEnd) == 0);
    CHECK(slotStart(1, 300, 260, AlignEnd) == 340);
    CHECK(slotStart(2, 300, 240, AlignEnd) == 660);
    CHECK(slotStart(2, 300, 240, AlignEnd) + 240 - 1 == 3 * 300 - 1); // last LED on the last row of slot 2
    CHECK(slotStart(2, 300, 240, AlignStart) == 600);
    CHECK(slotStart(1, 300, 300, AlignEnd) == 300);
    CHECK(slotStart(7, 2047, 1, AlignEnd) == 16375); // 7 x 2047 + 2046
    CHECK(slotStart(2, 300, 280, AlignStart) == 600); // strip 3 behind the empty slot 2
}

// 2D over the band: global coordinates only when the band splits into panels of the segment's height.
// Segment = LEDs 0-1639 of the strip, COLS_LINEAR: local (x, y) is strip LED x * 205 + y.
static bool onlyLit(const VirtualStrip& strip, uint16_t x, uint16_t y)
{
    const uint8_t* buf = strip.getBuffer();
    const uint8_t bpl = strip.getBytesPerLed();
    const uint32_t want = static_cast<uint32_t>(x) * 205u + y;
    uint32_t count = 0;
    bool hit = false;
    for (uint32_t i = 0; i < strip.getLedCount(); ++i)
    {
        if (buf[i * bpl] == 0) continue;
        ++count;
        hit = hit || i == want;
    }
    return count == 1 && hit;
}

static bool dark(const VirtualStrip& strip)
{
    for (size_t i = 0; i < strip.getBufferSize(); ++i)
        if (strip.getBuffer()[i] != 0) return false;
    return true;
}

static void testBand2D()
{
    VirtualStrip strip(1640, ColorOrder::RGB);
    Segment seg(&strip, 0, 1639);
    CHECK(seg.setGeometry(8, 205, LedTopology::COLS_LINEAR));
    EffectColumns cols;

    // Master of 4840 = 23 x 205 + 125 (1640 + 1600 + 1600): local 8 x 205 (before: every global pixel refused)
    seg.setVirtualBand(4840, 0);
    CHECK(!seg.isDistributed2D());
    CHECK(seg.getRenderWidth() == 8 && seg.getRenderHeight() == 205);
    CHECK(seg.setPixelGlobalXY(7, 204, 200, 0, 0) && onlyLit(strip, 7, 204));
    CHECK(!seg.setPixelGlobalXY(8, 0, 200, 0, 0));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);

    // Offset 1640 in whole columns, band 4840 not: local
    strip.clear();
    seg.setVirtualBand(4840, 1640);
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(seg.setPixelGlobalXY(0, 0, 200, 0, 0) && onlyLit(strip, 0, 0));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);

    // Band 4920 = 24 x 205: global matrix of 24 columns, this panel = columns 0-7
    strip.clear();
    seg.setVirtualBand(4920, 0);
    CHECK(seg.isDistributed2D() && seg.getRenderWidth() == 24);
    CHECK(seg.setPixelGlobalXY(7, 10, 200, 0, 0) && onlyLit(strip, 7, 10));
    CHECK(!seg.setPixelGlobalXY(8, 10, 200, 0, 0) && onlyLit(strip, 7, 10));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);

    // Second panel (offset 1640 = 8 columns): global 8-15 -> local 0-7
    strip.clear();
    seg.setVirtualBand(4920, 1640);
    CHECK(seg.isDistributed2D() && seg.getRenderWidth() == 24);
    CHECK(!seg.setPixelGlobalXY(7, 0, 200, 0, 0) && dark(strip));
    CHECK(seg.setPixelGlobalXY(8, 3, 200, 0, 0) && onlyLit(strip, 0, 3));
    strip.clear();
    CHECK(seg.setPixelGlobalXY(15, 3, 200, 0, 0) && onlyLit(strip, 7, 3));
    CHECK(!seg.setPixelGlobalXY(16, 3, 200, 0, 0) && onlyLit(strip, 7, 3));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 8 && cols.xTo == 16);

    // Offset not in whole columns: local (before: width 24 and nothing drawn)
    strip.clear();
    seg.setVirtualBand(4920, 100);
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(seg.setPixelGlobalXY(2, 2, 200, 0, 0) && onlyLit(strip, 2, 2));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);

    // Panel past the band end (columns 16-23 of 16): local (before: nothing drawn)
    strip.clear();
    seg.setVirtualBand(3280, 3280);
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(seg.setPixelGlobalXY(1, 1, 200, 0, 0) && onlyLit(strip, 1, 1));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8); // window 16-16 would leave 34-41 dark

    // Panel partly past the band end (columns 16-23 of 20): local (before: columns 4-7 kept the last frame)
    strip.clear();
    seg.setVirtualBand(4100, 3280);
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(seg.setPixelGlobalXY(6, 9, 200, 0, 0) && onlyLit(strip, 6, 9));
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);

    // Band not longer than the segment, and no band: local
    strip.clear();
    seg.setVirtualBand(1640, 0);
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(cols.begin(&seg, false) && cols.xFrom == 0 && cols.xTo == 8);
    seg.clearVirtualBand();
    CHECK(!seg.isDistributed2D() && seg.getRenderWidth() == 8);
    CHECK(seg.setPixelGlobalXY(7, 204, 200, 0, 0) && onlyLit(strip, 7, 204));
    CHECK(!seg.setPixelGlobalXY(0, 205, 200, 0, 0) && onlyLit(strip, 7, 204));

    // Geometry of the whole chain (24 x 205) on every device of 1640 LEDs: each device keeps its 8 columns
    VirtualStrip wideStrip(1640, ColorOrder::RGB);
    Segment wide(&wideStrip, 0, 1639);
    CHECK(wide.setGeometry(24, 205, LedTopology::COLS_LINEAR));
    const uint16_t offsets[3] = {0, 1640, 3280};
    for (uint8_t d = 0; d < 3; ++d)
    {
        wideStrip.clear();
        wide.setVirtualBand(4920, offsets[d]);
        CHECK(wide.isDistributed2D() && wide.getRenderWidth() == 24);
        const uint16_t first = static_cast<uint16_t>(d * 8);
        CHECK(wide.setPixelGlobalXY(first + 5, 4, 200, 0, 0) && onlyLit(wideStrip, 5, 4));
        if (first > 0) CHECK(!wide.setPixelGlobalXY(first - 1, 4, 200, 0, 0) && onlyLit(wideStrip, 5, 4));
        wide.setPixelGlobalXY(first + 8, 4, 200, 0, 0); // local column 8 = LED 1640: outside the segment
        CHECK(onlyLit(wideStrip, 5, 4));
        CHECK(wide.getPanelColumns() == 8);
        CHECK(cols.begin(&wide, false) && cols.xFrom == first && cols.xTo == first + 8);
    }

    // The same with row wiring: the LEDs fill all 24 columns (rows 0-67), so the second panel does not fit: local
    VirtualStrip rowStrip(1640, ColorOrder::RGB);
    Segment rows(&rowStrip, 0, 1639);
    CHECK(rows.setGeometry(24, 205, LedTopology::ROWS_LINEAR));
    rows.setVirtualBand(4920, 1640);
    CHECK(rows.getPanelColumns() == 24 && !rows.isDistributed2D() && rows.getRenderWidth() == 24);
    CHECK(rows.setPixelGlobalXY(20, 3, 200, 0, 0)); // local (20, 3) = LED 3 * 24 + 20 = 92
    CHECK(rowStrip.getBuffer()[92 * rowStrip.getBytesPerLed()] == 200);
    rows.setVirtualBand(4920, 0); // master: columns 0-23 of 24 fit
    CHECK(rows.isDistributed2D());

    // Tiled with depth 0 = tile height 205: column wiring, LEDs in columns 0-7, the slave shows global columns 8-15
    VirtualStrip tileStrip(1640, ColorOrder::RGB);
    Segment tiled(&tileStrip, 0, 1639);
    CHECK(tiled.setGeometry(24, 205, LedTopology::COLS_LINEAR_TILED));
    tiled.setVirtualBand(4920, 1640);
    CHECK(tiled.getPanelColumns() == 8 && tiled.isDistributed2D());
    CHECK(tiled.setPixelGlobalXY(13, 4, 200, 0, 0)); // local (5, 4) = LED 5 * 205 + 4
    CHECK(onlyLit(tileStrip, 5, 4));
    CHECK(cols.begin(&tiled, false) && cols.xFrom == 8 && cols.xTo == 16);
    // Tile height 50: the first block (24 x 50 = 1200 LEDs) fills all 24 columns, so the slave does not fit: local
    CHECK(tiled.setGeometry(24, 205, 50, LedTopology::COLS_LINEAR_TILED));
    CHECK(tiled.getPanelColumns() == 24 && !tiled.isDistributed2D());
}

int main()
{
    static EffektManagerData data[EM_COUNT];
    setupEms(data);
    testMasterKeepsBand(data);
    testOwnEmPausesBand(data);
    testFollowCue(data);
    testCueNeedsApply();
    testSlaveFollow(data);
    testBrightness();
    testReadPayload();
    testFollowState();
    testOwnState();
    testMasterCommandChanged();
    testEffectTimeWords();
    testSegmentEffectTime();
    testChainEffectTime();
    testChainEffectRestart();
    testColumnSlots();
    testBand2D();
    if (failures) { std::fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    std::printf("PASS: Effektkette EM bytes, band during an EM, payload padding, slave cue follow, brightness, own state, master command, effect time, column slots, 2D over the band\n");
    return 0;
}

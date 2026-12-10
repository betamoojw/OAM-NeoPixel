// Host test of the Effektkette EM sync: master EM bytes, virtual band during an EM, slave cue follow and brightness.
// Built by test/Test-ChainSync.ps1 with the OFM sources EffektManager.cpp, Segment.cpp, VirtualStrip.cpp, EffectSolid.cpp.
#include "EffektketteSync.h"
#include "VirtualStripSlots.h"
#include "effects/EffectSolid.h"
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
    // Full 14-byte KO: the first 12 bytes, nothing past the buffer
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
    testColumnSlots();
    if (failures) { std::fprintf(stderr, "%d check(s) failed\n", failures); return 1; }
    std::printf("PASS: Effektkette EM bytes, band during an EM, payload padding, slave cue follow, brightness, own state, master command, column slots\n");
    return 0;
}

// Native controls: fake SoC values, lifecycle markers and backend classification.
// These tests do not read or change physical driver/clock state.
#include "pacecar/metrics/SwitchSocProvider.h"
#include "pacecar/metrics/GraphicsApiProvider.h"
#include "pacecar/metrics/MetricsFingerprint.h"
#include "pacecar/overlay/Layout.h"
#include "u_graphics_api_marker.h"
#include <cassert>
#include <cstdio>
using namespace pacecar::metrics;

static void TestEmcStatus()
{
    constexpr auto rate = SWFAN_EMC_RATE_VALID;
    constexpr auto event = rate | SWFAN_EMC_EVENT_DRIVEN;
    SWFAN_EMC_STATUS emc{};
    emc.Version = SWFAN_EMC_STATUS_VERSION;
    emc.ActualKhz = 1600000;
    emc.BootKhz = 800000;
    auto check = [&](unsigned flags, unsigned age, bool available) {
        emc.Flags = flags;
        emc.SampleAgeMs = age;
        SwitchSocMetrics s{};
        ApplySwitchEmcStatus(s, emc, sizeof(emc));
        assert(((s.valid & SwitchRam) != 0) == available);
        assert(s.ramKhz == (available ? emc.ActualKhz : 0));
        assert(s.ramSampleAgeMs == age);
    };
    check(event, 30000, true); // SwitchFan .37 quiet steady state
    check(event, 0, true);     // SwitchFan .38 current cache
    check(event | SWFAN_EMC_MAILBOX_FAULT, 30000, false);
    check(event | SWFAN_EMC_TRANSITION_FAULT, 0, false);
    check(rate | SWFAN_EMC_MAILBOX_FAULT, 0, false);
    check(rate, 6000, true);
    check(rate, 6001, false);
    check(rate, 7000, false);
    check(rate | SWFAN_EMC_WATERMARK_IRQ, 7000, false);
    check(SWFAN_EMC_EVENT_DRIVEN, 0, false);
    emc.ActualKhz = 0;
    check(event, 0, false);

    SwitchSocMetrics s{};
    emc.ActualKhz = 1600000;
    ApplySwitchEmcStatus(s, emc, sizeof(emc) - 1);
    assert(!(s.valid & SwitchRam) && s.ramSampleAgeMs == UINT32_MAX);
    ++emc.Version;
    ApplySwitchEmcStatus(s, emc, sizeof(emc));
    assert(!(s.valid & SwitchRam) && s.ramKhz == 0);
    puts("PASS: .37/.38 EMC cache, legacy expiry, both faults, missing rate and packet guards");
}

static void TestGpuStatus()
{
    constexpr auto live = SWFAN_POWER_FLAG_LIVE_GPU_COUNTER;
    constexpr auto event = live | SWFAN_POWER_FLAG_EVENT_GPU_SAMPLE;
    SWFAN_POWER_STATUS power{};
    power.Version = SWFAN_POWER_STATUS_VERSION;
    power.IsLite = 1;
    power.GpuReportedKhz = 460800;
    power.TempValid = 1;
    power.TempSampleAgeMs = 6001;
    auto check = [&](unsigned flags, unsigned age, bool available) {
        power.Flags = flags;
        power.GpuSampleAgeMs = age;
        SwitchSocMetrics s{};
        assert(ApplySwitchPowerStatus(s, power, sizeof(power)) && s.nativeBridge);
        assert(((s.valid & SwitchGpu) != 0) == available);
        assert(s.gpuKhz == power.GpuReportedKhz && s.gpuSampleAgeMs == age);
        assert(!(s.valid & (SwitchSocTemp | SwitchBoardTemp)));
    };
    check(event, 0, true); // current .37/.38 Pattern C sample
    check(event, 30000, true);
    check(event, UINT32_MAX, false); // public ABI's no-sample sentinel
    check(live, 2000, true);
    check(live, 2001, false);
    check(SWFAN_POWER_FLAG_EVENT_GPU_SAMPLE, 0, false);
    check(SWFAN_POWER_FLAG_GPU_BRIDGE_SEEN, 0, false);
    power.GpuReportedKhz = 0;
    check(event, 0, false);

    SwitchSocMetrics s{};
    power.GpuReportedKhz = 460800;
    constexpr auto prefixBytes = offsetof(SWFAN_POWER_STATUS, CpuPolicyMinKhz);
    assert(!ApplySwitchPowerStatus(s, power, prefixBytes - 1));
    assert(ApplySwitchPowerStatus(s, power, sizeof(power) - 1) && !(s.valid & SwitchGpu));
    power.Version = 1;
    assert(ApplySwitchPowerStatus(s, power, prefixBytes) && !(s.valid & SwitchGpu));
    assert(ApplySwitchPowerStatus(s, power, sizeof(power)) && !(s.valid & SwitchGpu));
    power.Version = SWFAN_POWER_STATUS_VERSION + 1;
    assert(!ApplySwitchPowerStatus(s, power, sizeof(power)));
    power.Version = SWFAN_POWER_STATUS_VERSION;
    power.IsLite = 0;
    assert(!ApplySwitchPowerStatus(s, power, sizeof(power)));
    puts("PASS: event GPU samples, legacy expiry, live counter, no-sample and v1/v2 packet guards");
}

class FakeSoc final:public ISwitchSocSource {public:SwitchSocMetrics value;SwitchSocMetrics Read()override{return value;}};
int main(){
    TestEmcStatus();
    TestGpuStatus();
    auto source=std::make_unique<FakeSoc>();auto* fake=source.get();SwitchSocProvider provider(std::move(source));
    fake->value.valid=SwitchCpu|SwitchGpu|SwitchRam|SwitchSocTemp|SwitchBoardTemp|SwitchFan|SwitchBattery;
    fake->value.cpuKhz=1963500;fake->value.gpuKhz=998400;fake->value.ramKhz=1600000;
    fake->value.socTempC=42;fake->value.boardTempC=37;fake->value.fanPwm=76;fake->value.batteryPercent=97;
    MetricsSnapshot snap;snap.cpu.totalFrequencyMhz=1000;snap.cpu.cores.resize(4);
    assert(provider.Poll(snap)==S_OK && snap.cpu.totalFrequencyMhz==1963.5 && snap.gpu.coreClockMhz==998.4);
    assert(!snap.gpu.temperatureStatus.available); // SoC != independent GPU junction
    auto h=FingerprintSnapshot(snap);fake->value.batteryPercent=96;provider.Poll(snap);assert(h!=FingerprintSnapshot(snap));
    MetricsSnapshot copy;copy.CopyFrom(snap);assert(copy.soc.batteryPercent==96);
    fake->value={};provider.Poll(snap);assert(!snap.gpu.clockStatus.available&&snap.gpu.coreClockMhz==0&&snap.cpu.totalFrequencyMhz==0);
    assert(ClassifyGraphicsApi({})==0);
    assert(ClassifyGraphicsApi({true,false,true,false,false})==9);
    assert(ClassifyGraphicsApi({true,false,false,true,true})==10);
    assert(ClassifyGraphicsApi({true,false,false,false,true})==11);
    assert(ClassifyGraphicsApi({true,true,false,false,false})==2);
    assert(ClassifyGraphicsApi({true,false,false,false,false})==1);
    assert(ClassifyGraphicsApi({true,false,true,false,true})==0);
    assert(ClassifyGraphicsApi({true,true,false,false,true})==0);
    assert(ClassifyGraphicsApi({true,false,false,false,false,true})==0);
    assert(ClassifyGraphicsApi({false,false,false,false,false,true})==0);
    assert(ClassifyGraphicsApi({true,true,false,false,false,true})==0);
    assert(ClassifyGraphicsApi({true,false,true,false,false,true})==0);
    assert(ClassifyGraphicsApi({true,false,false,false,false,false,false})==0);
    GraphicsApiEvidence tgd3d{};tgd3d.tgd3dModule=true;tgd3d.tgd3dDevice=true;
    assert(ClassifyGraphicsApi(tgd3d)==3);
    tgd3d.vulkanDevice=true;assert(ClassifyGraphicsApi(tgd3d)==0); // simultaneous frontends
    tgd3d.vulkanDevice=false;tgd3d.dxvk11=true;assert(ClassifyGraphicsApi(tgd3d)==0);
    tgd3d.dxvk11=false;tgd3d.zinkScreen=true;assert(ClassifyGraphicsApi(tgd3d)==0);
    tgd3d.zinkScreen=false;tgd3d.modulesKnown=false;assert(ClassifyGraphicsApi(tgd3d)==0);
    util_graphics_api_marker first{},second{};util_graphics_api_marker_open(&first,2);util_graphics_api_marker_open(&second,2);
    assert(first.count&&*first.count==2);util_graphics_api_marker_close(&first);assert(*second.count==1);
    util_graphics_api_marker_close(&second);
    pacecar::Config config;config.general.view=pacecar::ViewMode::SwitchBar;
    auto layout=pacecar::overlay::LayoutSettingsFromConfig(config);
    assert(pacecar::overlay::MeasureLayout(layout).height<=58);
    puts("PASS: live SoC overrides nominal frequency; unavailable values clear; battery redraw; backend proof; Mesa marker lifetime; compact bar");
}

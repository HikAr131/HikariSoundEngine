// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Hikari
#include "output_recovery.h"
#include "audio_format.h"
#include <audioclient.h>
#include <cstdio>
#include <iterator>
#include <mutex>

namespace {
std::mutex playbackReportMutex;
hikari::PlaybackInitializeReport playbackReport;
// One playback setup runs on one thread from its format report to its result report.
struct PendingPlayback {
    bool active = false, closestFirst = false, closestPresent = false;
    const WAVEFORMATEX* cached = nullptr;
    std::string mix, closest, cachedFormat;
    unsigned checks = 0;
    bool accepted[2] = {};
};
thread_local PendingPlayback pendingPlayback;
// The last check of a setup ends with the reported result; an earlier one was followed by a retry, which upstream
// makes only after AUDCLNT_E_UNSUPPORTED_FORMAT, so Windows refused it unless the 1U check already had.
const char* checkOutcome(bool accepted, bool last, HRESULT hr) {
    if (!accepted) return "host";
    return last && SUCCEEDED(hr) ? "ok" : "windows";
}
std::string playbackDetail(const PendingPlayback& pending, HRESULT hr) {
    std::string path = "closest-first", mix = "none", closest = "none";
    if (pending.closestFirst) {
        if (pending.checks >= 1) closest = checkOutcome(pending.accepted[0], true, hr);
    } else {
        // A mix format the 1U check refused is reported as unsupported, so upstream retried whenever it had a match.
        const bool retried = pending.checks >= 2 || (pending.checks == 1 && !pending.accepted[0] && pending.closestPresent);
        path = retried ? "closest-retry" : "mix-first";
        if (pending.checks >= 1) mix = checkOutcome(pending.accepted[0], pending.checks == 1 && !retried, hr);
        if (pending.checks >= 2) closest = checkOutcome(pending.accepted[1], true, hr);
    }
    return path + " mix " + mix + " " + pending.mix + " closest " + closest + " " + pending.closest + " cached " + pending.cachedFormat;
}
}

void hikariOnPlaybackFormats(const WAVEFORMATEX* mix, const WAVEFORMATEX* closest, const WAVEFORMATEX* cached, int closestFirst) noexcept {
    try {
        auto& pending = pendingPlayback;
        pending = PendingPlayback();
        pending.closestFirst = closestFirst != 0; pending.closestPresent = closest != nullptr; pending.cached = cached;
        pending.mix = hikari::describeAudioFormat(mix); pending.closest = hikari::describeAudioFormat(closest);
        // Upstream caches a plain WAVEFORMATEX copy, so only its base fields exist.
        pending.cachedFormat = hikari::describeAudioFormat(cached, false);
        pending.active = true;
    } catch (...) { pendingPlayback.active = false; }
}

namespace hikari {
void notePlaybackFormatCheck(const WAVEFORMATEX* cached, bool accepted) noexcept {
    auto& pending = pendingPlayback;
    if (!pending.active || !cached || cached != pending.cached) return;
    if (pending.checks < 2) pending.accepted[pending.checks] = accepted;
    ++pending.checks;
}
}

void hikariOnPlaybackInitializeResult(HRESULT hr) noexcept {
    // The detail is only for the log; the result itself is reported whatever happens to it.
    std::string detail;
    try { if (pendingPlayback.active) detail = playbackDetail(pendingPlayback, hr); } catch (...) { detail.clear(); }
    pendingPlayback.active = false;
    try {
        std::lock_guard<std::mutex> lock(playbackReportMutex);
        playbackReport.sequence += 1; playbackReport.hr = hr; playbackReport.detail = std::move(detail);
    } catch (...) {}
}

namespace hikari {
PlaybackInitializeClass classifyPlaybackInitialize(long hr) noexcept {
    if (SUCCEEDED(hr)) return {};
    if (hr == AUDCLNT_E_DEVICE_IN_USE) return {true, true, "OUTPUT_EXCLUSIVE_LOCKED"};
    return {true, false, "INTERNAL"};
}
std::string formatHresult(long hr) {
    char text[11] = {};
    std::snprintf(text, sizeof(text), "0x%08lX", static_cast<unsigned long>(hr));
    return text;
}
std::uint64_t playbackInitializeSequence() noexcept {
    std::lock_guard<std::mutex> lock(playbackReportMutex);
    return playbackReport.sequence;
}
bool takePlaybackInitializeReport(std::uint64_t lastSeen, PlaybackInitializeReport& report) noexcept {
    std::lock_guard<std::mutex> lock(playbackReportMutex);
    if (playbackReport.sequence <= lastSeen) return false;
    report.sequence = playbackReport.sequence; report.hr = playbackReport.hr;
    // The detail is only for the log: without memory for it, the result still goes through.
    try { report.detail = playbackReport.detail; } catch (...) { report.detail.clear(); }
    return true;
}

void OutputRecovery::reset() noexcept { *this = OutputRecovery(); }
bool OutputRecovery::observe(long hr, std::uint64_t nowMs) noexcept {
    const auto kind = classifyPlaybackInitialize(hr);
    const auto next = !kind.failed ? Failure::none : (kind.exclusive ? Failure::exclusive : Failure::internal);
    const bool changed = next != failure_ || (next != Failure::none && hr != hresult_);
    if (next != Failure::none && failure_ != Failure::none && next != failure_) step_ = 0;
    failure_ = next;
    hresult_ = next == Failure::none ? 0 : hr;
    awaitingReport_ = false;
    // A success while upstream stays parked falls back to the unreported-park schedule; the step only
    // resets once upstream runs, so a failure after the playback Initialize cannot retry every 2 s.
    dueMs_ = nowMs + (next == Failure::exclusive ? probeIntervalMs : backoff());
    return changed;
}
OutputRecovery::Action OutputRecovery::poll(std::uint64_t nowMs, bool upstreamParked) noexcept {
    if (!upstreamParked) { parked_ = false; step_ = 0; return Action::none; }
    const bool probing = failure_ == Failure::exclusive && !awaitingReport_;
    if (!parked_) { parked_ = true; dueMs_ = nowMs + (probing ? probeIntervalMs : backoff()); }
    if (nowMs < dueMs_) return Action::none;
    if (!probing) return kick(nowMs);
    ++probes_;
    dueMs_ = nowMs + probeIntervalMs;
    return Action::probe;
}
OutputRecovery::Action OutputRecovery::probeResult(long hr, std::uint64_t nowMs) noexcept {
    // The next probe was scheduled when this one was issued.
    if (failure_ != Failure::exclusive || awaitingReport_ || classifyPlaybackInitialize(hr).exclusive) return Action::none;
    return kick(nowMs);
}
OutputRecovery::Action OutputRecovery::kick(std::uint64_t nowMs) noexcept {
    ++kicks_;
    if (step_ + 1 < std::size(backoffMs)) ++step_;
    // Probing pauses until the retried upstream reinit reports again.
    awaitingReport_ = true;
    dueMs_ = nowMs + backoff();
    return Action::kick;
}
Json OutputRecovery::lastError(const std::string& deviceDisplayName) const {
    if (!active()) return Json();
    return Json::object({{"ok", false}, {"code", classifyPlaybackInitialize(hresult_).code},
        {"message", exclusive() ? "Output endpoint is in exclusive use by another application" : "Audio output initialization failed"},
        {"hresult", formatHresult(hresult_)}, {"device", deviceDisplayName}});
}

bool outputReady(bool outputInitialized, bool upstreamParked, bool virtualIsDefault, bool noDefaultSwitch) noexcept {
    return outputInitialized && !upstreamParked && (virtualIsDefault || noDefaultSwitch);
}
std::string visibleEngineState(const std::string& baseState, bool audioRunning, bool paused,
    bool outputFailed, bool bypass, bool processing, bool ready) {
    if (!audioRunning || baseState == "yielded" || paused) return baseState;
    if (outputFailed) return "idle-no-device";
    if (bypass) return "bypassed";
    if (processing) return "processing";
    return ready ? "ready" : "starting";
}
}

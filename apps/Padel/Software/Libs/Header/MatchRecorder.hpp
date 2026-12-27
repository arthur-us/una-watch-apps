// Writes the match as a FIT activity (timer events + one heart-rate record per second).
#ifndef MATCH_RECORDER_HPP
#define MATCH_RECORDER_HPP

#include <ctime>
#include <memory>

#include "SDK/Kernel/Kernel.hpp"
#include "SDK/Fit/FitProfile.hpp"
#include "SDK/Fit/FitWriter.hpp"
#include "SDK/Fit/RecordingMarker.hpp"

class MatchRecorder {
public:
    explicit MatchRecorder(const SDK::Kernel& kernel);

    bool start(std::time_t now);
    void addRecord(std::time_t now, uint8_t hr);
    bool save(std::time_t now, uint32_t durationSec, uint8_t hrAvg, uint8_t hrMax, uint16_t kcal);
    void discard();
    void recover() { mMarker.recover(); }

private:
    void event(std::time_t t, SDK::Fit::EventType type);
    void checkpoint(std::time_t now);

    const SDK::Kernel&                      mKernel;
    SDK::Fit::RecordingMarker               mMarker;
    std::unique_ptr<SDK::Interface::IFile>  mFile;
    std::unique_ptr<SDK::Fit::FitWriter>    mFit;
    std::time_t                             mStart     = 0;
    std::time_t                             mLastFlush = 0;
};

#endif  // MATCH_RECORDER_HPP

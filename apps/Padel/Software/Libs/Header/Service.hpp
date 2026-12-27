#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <ctime>

#include "SDK/Kernel/KernelProviderService.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"

#include "Commands.hpp"
#include "MatchRecorder.hpp"
#include "PadelScore.hpp"

class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    void run();

private:
    void onAction(const CustomMessage::ActionMsg& msg);
    void onSecond();
    void publish();
    void finish(bool save);
    void vibrate(uint8_t effect);
    void loadSettings();
    void saveSettings();
    void loadHrZones();
    uint8_t zoneOf(uint8_t hr) const;

    SDK::Kernel&            mKernel;
    SDK::Sensor::Connection mHr;
    SDK::Sensor::Connection mSteps;
    Padel::Match            mMatch;
    MatchRecorder           mRecorder;
    CustomMessage::Phase    mPhase    = CustomMessage::Phase::SETUP;
    bool                    mGui      = false;
    uint8_t                 mEventSeq = 0;
    uint32_t                mStartMs  = 0;
    uint32_t                mTickMs   = 0;
    uint32_t                mFinalSec = 0;
    float                   mBpm      = 0.0f;
    uint8_t                 mShownHr  = 0;
    uint8_t                 mZones[5] = {95, 114, 133, 152, 171};   // lower bounds, zones 1..5
    uint8_t                 mGolden      = 1;
    uint8_t                 mFirstServer = 0;
    CustomMessage::Court    mCourt       = CustomMessage::Court::BLUE;
    uint32_t                mHrAt     = 0;
    uint32_t                mHrSum    = 0;
    uint32_t                mHrCount  = 0;
    uint8_t                 mHrMax    = 0;
    float                   mKcal      = 0.0f;
    float                   mWeightKg  = 70.0f;   // replaced by the watch's profile
    uint32_t                mStepsNow  = 0;       // counter since boot
    uint32_t                mStepsFrom = 0;
    bool                    mStepsSeen = false;
    uint8_t                 mMinutes[240] = {};   // average heart rate per minute
    uint32_t                mMinuteSum   = 0;
    uint32_t                mMinuteCount = 0;
    uint16_t                mMinuteUsed  = 0;
    uint32_t                mSeconds     = 0;
};

#endif  // SERVICE_HPP

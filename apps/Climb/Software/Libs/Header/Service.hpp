#ifndef SERVICE_HPP
#define SERVICE_HPP

#include <ctime>

#include "SDK/Kernel/KernelProviderService.hpp"
#include "SDK/SensorLayer/SensorConnection.hpp"

#include "Commands.hpp"
#include "Recorder.hpp"
#include "Session.hpp"

class Service
{
public:
    explicit Service(SDK::Kernel& kernel);
    void run();

private:
    void onAction(CustomMessage::Action action, uint8_t arg);
    void onSecond();
    void publish();
    void finish(bool save);
    void vibrate(uint8_t effect);
    void loadSettings();
    void saveSettings();
    void loadHrZones();
    uint8_t zoneOf(uint8_t hr) const;
    uint8_t hrAverage() const { return mHrCount ? static_cast<uint8_t>(mHrSum / mHrCount) : 0; }

    SDK::Kernel&            mKernel;
    SDK::Sensor::Connection mHr;
    Bloc::Session           mSession;
    Recorder                mRecorder;
    CustomMessage::View     mView{};          // phase, settings, current boulder
    bool                    mGui     = false;
    bool                    mActive  = false; // a session is being recorded
    uint8_t                 mZones[5] = {95, 114, 133, 152, 171};
    uint32_t                mTickMs  = 0;
    uint32_t                mStartMs = 0;
    float                   mBpm     = 0.0f;
    uint32_t                mHrAt    = 0;
    uint32_t                mHrSum   = 0;
    uint32_t                mHrCount = 0;
    uint8_t                 mHrMax   = 0;
    float                   mKcal     = 0.0f;
    float                   mWeightKg = 70.0f;   // replaced by the watch's profile
};

#endif  // SERVICE_HPP

#include "Service.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"
#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRate.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserStepCounter.hpp"

#define LOG_MODULE_PRX      "Padel"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using CustomMessage::Action;
using CustomMessage::Phase;
using Vibro = SDK::Message::RequestVibroPlay;

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mHr(SDK::Sensor::Type::HEART_RATE, 1000.0f)
    , mSteps(SDK::Sensor::Type::STEP_COUNTER, 1000.0f)
    , mRecorder(kernel)
{}

void Service::run()
{
    mRecorder.recover();
    loadSettings();
    loadHrZones();
    mHr.connect();
    mSteps.connect();
    mTickMs = mKernel.sys.getTimeMs();

    while (true) {
        SDK::MessageBase* msg = nullptr;
        if (mKernel.comm.getMessage(msg, 250)) {
            switch (msg->getType()) {
                case SDK::MessageType::COMMAND_APP_STOP:
                    if (mPhase != Phase::SETUP) {
                        finish(true);          // never lose a match
                    }
                    mHr.disconnect();
                    mSteps.disconnect();
                    mKernel.comm.releaseMessage(msg);
                    return;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_RUN:
                    mGui = true;
                    publish();
                    break;

                case SDK::MessageType::COMMAND_APP_NOTIF_GUI_STOP:
                    mGui = false;
                    break;

                case CustomMessage::ACTION:
                    onAction(*static_cast<CustomMessage::ActionMsg*>(msg));
                    break;

                case SDK::MessageType::EVENT_SENSOR_LAYER_DATA: {
                    auto* e = static_cast<SDK::Message::Sensor::EventData*>(msg);
                    SDK::Sensor::DataBatch batch(e->data, e->count, e->stride);
                    if (mHr.matchesDriver(e->handle) && batch.size() > 0) {
                        SDK::SensorDataParser::HeartRate hr(batch[batch.size() - 1]);
                        if (hr.isDataValid() && hr.getBpm() > 0.0f) {
                            mBpm  = hr.getBpm();
                            mHrAt = mKernel.sys.getTimeMs();
                        }
                    }
                    if (mSteps.matchesDriver(e->handle) && batch.size() > 0) {
                        SDK::SensorDataParser::StepCounter st(batch[batch.size() - 1]);
                        if (st.isDataValid()) {
                            mStepsNow = st.getStepCount();
                            if (!mStepsSeen) {
                                mStepsSeen = true;
                                mStepsFrom = mStepsNow;
                            }
                        }
                    }
                } break;

                default:
                    break;
            }
            mKernel.comm.releaseMessage(msg);
        }

        if (mKernel.sys.getTimeMs() - mTickMs >= 1000) {
            mTickMs += 1000;
            onSecond();
        }
    }
}

void Service::onSecond()
{
    if (mPhase != Phase::PLAYING) {
        return;
    }
    // A reading older than 5 s is not recorded as current.
    const bool fresh = mBpm > 0.0f && mKernel.sys.getTimeMs() - mHrAt < 5000;
    const uint8_t hr = fresh ? static_cast<uint8_t>(mBpm) : 0;
    mRecorder.addRecord(std::time(nullptr), hr);
    // Estimate only: an effort level (MET) picked from the heart-rate zone,
    // times body weight. Without a reading, the sport's usual average.
    static const float kMet[] = {2.0f, 4.0f, 5.5f, 7.0f, 9.0f, 11.0f};
    mKcal += (hr ? kMet[zoneOf(hr)] : 6.0f) * mWeightKg / 3600.0f;
    if (hr != mShownHr) {
        mShownHr = hr;
        publish();
    }
    if (hr) {
        mHrSum += hr;
        ++mHrCount;
        mMinuteSum += hr;
        ++mMinuteCount;
        if (hr > mHrMax) {
            mHrMax = hr;
        }
    }
    if (++mSeconds % 60 == 0 && mMinuteUsed < sizeof(mMinutes)) {
        mMinutes[mMinuteUsed++] = mMinuteCount ? static_cast<uint8_t>(mMinuteSum / mMinuteCount) : 0;
        mMinuteSum = mMinuteCount = 0;
    }
}

void Service::onAction(const CustomMessage::ActionMsg& msg)
{
    switch (msg.action) {
        case Action::SETTINGS:
            mGolden      = msg.golden <= Padel::STAR ? msg.golden : Padel::GOLDEN;
            mFirstServer = msg.firstServer ? 1 : 0;
            mCourt       = msg.court;
            saveSettings();
            break;

        case Action::START: {
            if (mPhase != Phase::SETUP) {
                return;
            }
            mMatch.start(msg.golden <= Padel::STAR ? static_cast<Padel::Rule>(msg.golden) : Padel::GOLDEN, msg.firstServer ? Padel::THEM : Padel::US);
            if (!mRecorder.start(std::time(nullptr))) {
                LOG_ERROR("Cannot create the activity file\n");
            }
            mStartMs = mTickMs = mKernel.sys.getTimeMs();
            mHrSum = mHrCount = mMinuteSum = mMinuteCount = mSeconds = 0;
            mMinuteUsed = 0;
            mHrMax      = 0;
            mKcal       = 0.0f;
            mStepsFrom  = mStepsNow;
            mShownHr    = 0;
            mPhase      = Phase::PLAYING;
            vibrate(Vibro::STRONG_CLICK_100);
        } break;

        case Action::POINT_US:
        case Action::POINT_THEM: {
            if (mPhase != Phase::PLAYING) {
                return;
            }
            mMatch.point(msg.action == Action::POINT_US ? Padel::US : Padel::THEM);
            const Padel::State& s = mMatch.state();
            if (s.event != Padel::NONE) {
                ++mEventSeq;
            }
            if (s.over) {
                mPhase    = Phase::FINISHED;
                mFinalSec = (mKernel.sys.getTimeMs() - mStartMs) / 1000;
                vibrate(Vibro::ALERT_750MS_100);
            } else {
                vibrate(s.event != Padel::NONE ? Vibro::SHORT_DOUBLE_CLICK_STRONG_1_100
                                               : Vibro::STRONG_CLICK_100);
            }
        } break;

        case Action::UNDO:
            if (mMatch.undo()) {
                mPhase = Phase::PLAYING;
                vibrate(Vibro::SOFT_BUMP_100);
            }
            break;

        case Action::FINISH:
            if (mPhase != Phase::PLAYING) {
                return;
            }
            mPhase    = Phase::FINISHED;
            mFinalSec = (mKernel.sys.getTimeMs() - mStartMs) / 1000;
            break;

        case Action::RESUME_MATCH:       // back from an early finish
            if (mPhase == Phase::FINISHED && !mMatch.state().over) {
                mPhase = Phase::PLAYING;
            }
            break;

        case Action::SAVE:
            finish(true);
            break;

        case Action::DISCARD:
            finish(false);
            break;
    }
    publish();
}

void Service::finish(bool save)
{
    if (mPhase == Phase::SETUP) {
        return;
    }
    const uint32_t sec = mPhase == Phase::FINISHED ? mFinalSec
                                                   : (mKernel.sys.getTimeMs() - mStartMs) / 1000;
    if (save) {
        const uint8_t avg = mHrCount ? static_cast<uint8_t>(mHrSum / mHrCount) : 0;
        if (!mRecorder.save(std::time(nullptr), sec, avg, mHrMax, static_cast<uint16_t>(mKcal))) {
            LOG_ERROR("Match not saved\n");
        }
    } else {
        mRecorder.discard();
    }
    mPhase = Phase::SETUP;
}

void Service::publish()
{
    if (!mGui) {
        return;
    }
    CustomMessage::View v;
    v.phase      = mPhase;
    v.score      = mMatch.state();
    v.goldenRule = mPhase == Phase::SETUP ? mGolden : static_cast<uint8_t>(mMatch.rule());
    v.eventSeq   = mEventSeq;
    v.hr         = mShownHr;
    v.hrMax      = mHrMax;
    v.kcal       = static_cast<uint16_t>(mKcal);
    v.steps      = mStepsSeen ? mStepsNow - mStepsFrom : 0;
    v.hrZone      = zoneOf(mShownHr);
    v.court       = mCourt;
    v.firstServer = mFirstServer;
    v.hrAvg      = mHrCount ? static_cast<uint8_t>(mHrSum / mHrCount) : 0;
    v.durationSec = mPhase == Phase::FINISHED ? mFinalSec : 0;

    // Squeeze the per-minute averages (plus the running minute) into kHrBars bars.
    const uint8_t current = mMinuteCount ? static_cast<uint8_t>(mMinuteSum / mMinuteCount) : 0;
    const uint32_t n = mMinuteUsed + (current ? 1u : 0u);
    for (uint32_t b = 0; n && b < CustomMessage::kHrBars; ++b) {
        const uint32_t i = b * n / CustomMessage::kHrBars;
        v.hrBars[b] = i < mMinuteUsed ? mMinutes[i] : current;
    }
    SDK::send_msg<CustomMessage::StateMsg>(mKernel, v);
}

void Service::vibrate(uint8_t effect)
{
    if (auto msg = SDK::make_msg<Vibro>(mKernel)) {
        msg->notes[0].effect = effect;
        msg->notesCount      = 1;
        msg.send();
    }
}

namespace {
constexpr const char* kSettingsFile = "settings.bin";
}

// Three bytes: deuce rule, first serve, court colour.
void Service::loadSettings()
{
    auto file = mKernel.fs.file(kSettingsFile);
    uint8_t data[3] = {};
    size_t  read    = 0;
    if (!file || !file->open(false)) {
        return;                       // first launch: keep the defaults
    }
    if (file->read(reinterpret_cast<char*>(data), sizeof(data), read) && read == sizeof(data)) {
        mGolden      = data[0] <= Padel::STAR ? data[0] : Padel::GOLDEN;
        mFirstServer = data[1] ? 1 : 0;
        mCourt       = static_cast<CustomMessage::Court>(data[2] % 3);
    }
    file->close();
}

void Service::saveSettings()
{
    auto file = mKernel.fs.file(kSettingsFile);
    const uint8_t data[3] = {mGolden, mFirstServer, static_cast<uint8_t>(mCourt)};
    size_t written = 0;
    if (!file || !file->open(true, true)) {
        LOG_ERROR("Cannot save the settings\n");
        return;
    }
    file->write(reinterpret_cast<const char*>(data), sizeof(data), written);
    file->close();
}

// The player's own zones, as set on the watch.
void Service::loadHrZones()
{
    if (auto msg = SDK::make_msg<SDK::Message::RequestSystemSettings>(mKernel)) {
        if (msg.send(100) && msg.ok()) {
            if (msg->weightKg > 20.0f) {
                mWeightKg = msg->weightKg;
            }
            for (uint8_t i = 0; i < 5 && i < msg->heartRateCount; ++i) {
                mZones[i] = msg->heartRateTh[i];
            }
        }
    }
}

uint8_t Service::zoneOf(uint8_t hr) const
{
    uint8_t zone = 0;
    while (zone < 5 && hr >= mZones[zone]) {
        ++zone;
    }
    return zone;
}

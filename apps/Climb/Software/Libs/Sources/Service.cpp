#include "Service.hpp"

#include "SDK/Interfaces/IFileSystem.hpp"
#include "SDK/Messages/CommandMessages.hpp"
#include "SDK/Messages/MessageGuard.hpp"
#include "SDK/Messages/SensorLayerMessages.hpp"
#include "SDK/SensorLayer/SensorDataBatch.hpp"
#include "SDK/SensorLayer/DataParsers/SensorDataParserHeartRate.hpp"

#define LOG_MODULE_PRX      "Climb"
#define LOG_MODULE_LEVEL    LOG_LEVEL_INFO
#include "SDK/UnaLogger/Logger.h"

using CustomMessage::Action;
using CustomMessage::Phase;
using Vibro = SDK::Message::RequestVibroPlay;

Service::Service(SDK::Kernel& kernel)
    : mKernel(kernel)
    , mHr(SDK::Sensor::Type::HEART_RATE, 1000.0f)
    , mRecorder(kernel)
{}

void Service::run()
{
    mRecorder.recover();
    loadSettings();
    loadHrZones();
    mHr.connect();
    mTickMs = mKernel.sys.getTimeMs();

    while (true) {
        SDK::MessageBase* msg = nullptr;
        if (mKernel.comm.getMessage(msg, 250)) {
            switch (msg->getType()) {
                case SDK::MessageType::COMMAND_APP_STOP:
                    finish(true);                 // never lose a session
                    mHr.disconnect();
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
                    {
                    auto* a = static_cast<CustomMessage::ActionMsg*>(msg);
                    onAction(a->action, a->arg);
                }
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
    if (!mActive || mView.phase == Phase::SUMMARY) {
        return;
    }
    const bool fresh = mBpm > 0.0f && mKernel.sys.getTimeMs() - mHrAt < 5000;
    const uint8_t hr = fresh ? static_cast<uint8_t>(mBpm) : 0;
    mRecorder.addRecord(std::time(nullptr), hr);
    // Estimate only: an effort level (MET) picked from the heart-rate zone,
    // times body weight. Without a reading, the sport's usual average.
    static const float kMet[] = {2.0f, 4.0f, 5.5f, 7.0f, 9.0f, 11.0f};
    mKcal += (hr ? kMet[zoneOf(hr)] : 4.0f) * mWeightKg / 3600.0f;
    if (hr) {
        mHrSum += hr;
        ++mHrCount;
        if (hr > mHrMax) {
            mHrMax = hr;
        }
    }

    bool changed = hr != mView.hr;
    mView.hr     = hr;
    if (mView.phase == Phase::CLIMB && mView.climbSec < UINT16_MAX) {
        ++mView.climbSec;
        changed = true;
    }
    if (mView.phase == Phase::REST && mView.restElapsed < UINT16_MAX) {
        ++mView.restElapsed;
        if (mView.restLeft > 0 && --mView.restLeft == 0) {
            vibrate(Vibro::ALERT_750MS_100);   // only when a rest length was chosen
        }
        changed = true;
    }
    if (changed) {
        publish();
    }
}

void Service::onAction(Action action, uint8_t arg)
{
    const Phase phase = mView.phase;
    switch (action) {
        case Action::TOGGLE_SCALE:
            if (phase != Phase::SETUP) { return; }
            mView.scale = mView.scale == Bloc::Scale::FONT ? Bloc::Scale::V : Bloc::Scale::FONT;
            saveSettings();
            break;

        case Action::CYCLE_REST:
            if (phase != Phase::SETUP) { return; }
            mView.restTotal = mView.restTotal >= 300 ? 0      // back to free rest
                            : mView.restTotal >= 180 ? 300
                            : static_cast<uint16_t>(mView.restTotal + 60);
            saveSettings();
            break;

        case Action::START:
            if (phase != Phase::SETUP) { return; }
            mSession.reset();
            mActive = mRecorder.start(std::time(nullptr));
            if (!mActive) {
                LOG_ERROR("Cannot create the activity file\n");
                mActive = true;             // still usable as a logbook
            }
            mStartMs = mTickMs = mKernel.sys.getTimeMs();
            mHrSum = mHrCount = 0;
            mHrMax        = 0;
            mKcal         = 0.0f;
            mView.firstRow = 0;
            mView.hr      = 0;
            mView.boulder = 1;
            mView.phase   = Phase::PICK;
            break;

        case Action::HARDER:
            if (phase != Phase::PICK || mView.grade + 1 >= Bloc::kGrades) { return; }
            ++mView.grade;
            break;

        case Action::EASIER:
            if (phase != Phase::PICK || mView.grade == 0) { return; }
            --mView.grade;
            break;

        case Action::CLIMB:
            if (phase != Phase::PICK) { return; }
            mView.climbSec = 0;
            mView.phase    = Phase::CLIMB;
            mTickMs        = mKernel.sys.getTimeMs();
            vibrate(Vibro::STRONG_CLICK_100);
            break;

        case Action::STOP:
            if (phase != Phase::CLIMB) { return; }
            mView.phase = Phase::RESULT;
            vibrate(Vibro::STRONG_CLICK_100);
            break;

        case Action::KEEP_CLIMBING:         // stopped by mistake
            if (phase != Phase::RESULT) { return; }
            mView.phase = Phase::CLIMB;
            break;

        case Action::SENT:
        case Action::FAIL:
            if (phase != Phase::RESULT) { return; }
            mView.lastSent = action == Action::SENT ? 1 : 0;
            mSession.log(mView.grade, mView.lastSent != 0, mView.boulder, mView.climbSec);
            mView.restLeft    = mView.restTotal;
            mView.restElapsed = 0;
            mView.phase    = Phase::REST;
            mTickMs        = mKernel.sys.getTimeMs();
            vibrate(mView.lastSent ? Vibro::SHORT_DOUBLE_CLICK_STRONG_1_100 : Vibro::SOFT_BUMP_100);
            break;

        case Action::NEXT:
            if (phase != Phase::REST) { return; }
            if (mView.boulder < 255) { ++mView.boulder; }
            mView.phase = Phase::PICK;
            break;

        case Action::RETRY:
            if (phase != Phase::REST) { return; }
            mView.climbSec = 0;
            mView.phase    = Phase::CLIMB;
            mTickMs        = mKernel.sys.getTimeMs();
            vibrate(Vibro::STRONG_CLICK_100);
            break;

        case Action::CANCEL:
            if (phase != Phase::CLIMB) { return; }
            mView.phase = Phase::PICK;
            break;

        case Action::UNDO:                  // wrong button after an attempt
            if (phase != Phase::REST || !mSession.undo()) { return; }
            mView.phase = Phase::RESULT;
            break;

        case Action::FINISH:
            if (!mActive) { return; }
            mView.durationSec = (mKernel.sys.getTimeMs() - mStartMs) / 1000;
            mView.phase       = Phase::SUMMARY;
            break;

        case Action::RESUME_SESSION:
            if (phase != Phase::SUMMARY) { return; }
            mView.phase = Phase::PICK;
            break;

        case Action::HISTORY:
            mView.firstRow = arg;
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
    if (!mActive) {
        return;
    }
    // A session with no attempt is not worth an activity.
    if (save && mSession.tally().attempts() > 0) {
        const uint32_t sec = mView.phase == Phase::SUMMARY
                                 ? mView.durationSec
                                 : (mKernel.sys.getTimeMs() - mStartMs) / 1000;
        if (!mRecorder.save(std::time(nullptr), sec, hrAverage(), mHrMax,
                            static_cast<uint16_t>(mKcal))) {
            LOG_ERROR("Session not saved\n");
        }
    } else {
        mRecorder.discard();
    }
    mActive     = false;
    mView.phase = Phase::SETUP;
}

void Service::publish()
{
    if (!mGui) {
        return;
    }
    mView.hrZone = zoneOf(mView.hr);
    mView.hrAvg  = hrAverage();
    mView.tally  = mSession.tally();
    mView.hrMax      = mHrMax;
    mView.kcal       = static_cast<uint16_t>(mKcal);
    mView.climbTotal = mSession.climbSeconds();
    mView.logged     = mSession.attempts();
    for (uint8_t i = 0; i < CustomMessage::kRows; ++i) {
        const uint8_t n = static_cast<uint8_t>(mView.firstRow + i);
        mView.rows[i] = n < mView.logged ? mSession.attempt(n) : Bloc::Attempt{};
    }
    SDK::send_msg<CustomMessage::StateMsg>(mKernel, mView);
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

// Three bytes: format, grade scale, rest length in minutes (0 = free).
void Service::loadSettings()
{
    auto file = mKernel.fs.file(kSettingsFile);
    uint8_t data[3] = {};
    size_t  read    = 0;
    if (!file || !file->open(false)) {
        return;
    }
    if (file->read(reinterpret_cast<char*>(data), sizeof(data), read) && read == sizeof(data)) {
        if (data[0] == 2) {
            mView.scale = data[1] ? Bloc::Scale::V : Bloc::Scale::FONT;
            if (data[2] <= 3 || data[2] == 5) {
                mView.restTotal = static_cast<uint16_t>(data[2] * 60);
            }
        }
    }
    file->close();
}

void Service::saveSettings()
{
    auto file = mKernel.fs.file(kSettingsFile);
    const uint8_t data[3] = {2, static_cast<uint8_t>(mView.scale),
                             static_cast<uint8_t>(mView.restTotal / 60)};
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

#include "MatchRecorder.hpp"

#include <cstdio>
#include <cstring>

#include "SDK/Interfaces/IFileSystem.hpp"

namespace fit = SDK::Fit;

namespace {
constexpr const char* kDir = "Activity";
enum Local : uint8_t { FILE_ID, EVENT, RECORD, LAP, SESSION, ACTIVITY };

uint32_t fitTime(std::time_t t) { return static_cast<uint32_t>(t - 631065600); }
}  // namespace

MatchRecorder::MatchRecorder(const SDK::Kernel& kernel)
    : mKernel(kernel), mMarker(kernel.fs, kDir)
{}

bool MatchRecorder::start(std::time_t now)
{
    std::tm tm{};
    localtime_r(&now, &tm);
    char path[128]{};
    const int len = snprintf(path, sizeof(path), "%s/%04d%02d/", kDir, tm.tm_year + 1900, tm.tm_mon + 1);
    if (len <= 0 || !mKernel.fs.mkdir(path)) {
        return false;
    }
    snprintf(path + len, sizeof(path) - len, "activity_%04d%02d%02dT%02d%02d%02d.fit",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);

    mFile = mKernel.fs.file(path);
    if (!mFile || !mFile->open(true, true)) {
        mFile.reset();
        return false;
    }
    mStart = mLastFlush = now;
    mFit = std::make_unique<fit::FitWriter>(*mFile);
    mFit->begin(0);

    const uint8_t nameLen = static_cast<uint8_t>(std::strlen(fit::kProductName) + 1);
    mFit->defineMessage(FILE_ID, fit::mesgNum(fit::MesgNum::FileId),
        {fit::field::FileId::Type, fit::field::FileId::Manufacturer,
         fit::field::FileId::Product, fit::field::FileId::SerialNumber,
         fit::field::FileId::TimeCreated,
         {fit::field::FileId::kProductNameNum, fit::BaseType::String, nameLen}});
    mFit->data(FILE_ID)
        .u8(static_cast<uint8_t>(fit::File::Activity))
        .u16(static_cast<uint16_t>(fit::Manufacturer::Una))
        .u16(static_cast<uint16_t>(fit::Product::UnaWatch))
        .u32(0).u32(fitTime(now)).str(fit::kProductName, nameLen).write();

    mFit->defineMessage(EVENT, fit::mesgNum(fit::MesgNum::Event),
        {fit::field::Event::Timestamp, fit::field::Event::EventField, fit::field::Event::EventType});
    mFit->defineMessage(RECORD, fit::mesgNum(fit::MesgNum::Record),
        {fit::field::Record::Timestamp, fit::field::Record::HeartRate});
    mFit->defineMessage(LAP, fit::mesgNum(fit::MesgNum::Lap),
        {fit::field::Lap::Timestamp, fit::field::Lap::StartTime,
         fit::field::Lap::TotalElapsedTime, fit::field::Lap::TotalTimerTime,
         fit::field::Lap::AvgHeartRate, fit::field::Lap::MaxHeartRate});
    mFit->defineMessage(SESSION, fit::mesgNum(fit::MesgNum::Session),
        {fit::field::Session::Timestamp, fit::field::Session::StartTime,
         fit::field::Session::TotalElapsedTime, fit::field::Session::TotalTimerTime,
         fit::field::Session::NumLaps, fit::field::Session::Sport, fit::field::Session::SubSport,
         fit::field::Session::AvgHeartRate, fit::field::Session::MaxHeartRate,
         fit::field::Session::TotalCalories});
    mFit->defineMessage(ACTIVITY, fit::mesgNum(fit::MesgNum::Activity),
        {fit::field::Activity::Timestamp, fit::field::Activity::TotalTimerTime,
         fit::field::Activity::NumSessions});
    event(now, fit::EventType::Start);
    checkpoint(now);

    if (!mFit->ok()) {
        discard();
        return false;
    }
    return true;
}

void MatchRecorder::event(std::time_t t, fit::EventType type)
{
    mFit->data(EVENT).u32(fitTime(t)).u8(static_cast<uint8_t>(fit::Event::Timer))
        .u8(static_cast<uint8_t>(type)).write();
}

void MatchRecorder::checkpoint(std::time_t now)
{
    if (mFit && mFit->ok() && mFile->flush()) {
        mMarker.write(mFile->getPath(), static_cast<uint32_t>(mFile->getPosition()));
        mLastFlush = now;
    }
}

void MatchRecorder::addRecord(std::time_t now, uint8_t hr)
{
    if (!mFit) {
        return;
    }
    mFit->data(RECORD).u32(fitTime(now)).u8(hr ? hr : 0xFF).write();
    if (now - mLastFlush >= 30) {
        checkpoint(now);
    }
}

bool MatchRecorder::save(std::time_t now, uint32_t durationSec, uint8_t hrAvg, uint8_t hrMax, uint16_t kcal)
{
    if (!mFit) {
        return false;
    }
    const uint32_t ms  = durationSec * 1000u;
    const uint8_t  avg = hrAvg ? hrAvg : 0xFF;
    const uint8_t  max = hrMax ? hrMax : 0xFF;
    event(now, fit::EventType::Stop);
    mFit->data(LAP).u32(fitTime(now)).u32(fitTime(mStart)).u32(ms).u32(ms).u8(avg).u8(max).write();
    mFit->data(SESSION).u32(fitTime(now)).u32(fitTime(mStart)).u32(ms).u32(ms).u16(1)
        .u8(static_cast<uint8_t>(fit::Sport::Training))
        .u8(static_cast<uint8_t>(fit::SubSport::Generic)).u8(avg).u8(max).u16(kcal).write();
    mFit->data(ACTIVITY).u32(fitTime(now)).u32(ms).u16(1).write();

    bool ok = mFit->finish() && mFit->ok();
    mFit.reset();
    ok = mFile->flush() && ok;
    ok = mFile->close() && ok;
    if (ok) {
        mMarker.remove();
    }
    mFile.reset();
    return ok;
}

void MatchRecorder::discard()
{
    mFit.reset();
    if (mFile) {
        mMarker.remove();
        mFile->close();
        mFile->remove();
        mFile.reset();
    }
}

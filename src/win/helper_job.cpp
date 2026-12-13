#include "helper_job.h"

namespace helper_job {

HANDLE create() {
  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (!job) return nullptr;
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
  li.BasicLimitInformation.LimitFlags = kLimits;
  li.BasicLimitInformation.ActiveProcessLimit = 1;
  li.ProcessMemoryLimit = kMemoryLimit;
  if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li)) {
    // (the one limit that must hold: the helper ends with Cue)
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    li.BasicLimitInformation.ActiveProcessLimit = 0;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li)) {
      CloseHandle(job);
      return nullptr;
    }
  }
  JOBOBJECT_BASIC_UI_RESTRICTIONS ui{kUi};
  SetInformationJobObject(job, JobObjectBasicUIRestrictions, &ui, sizeof ui);  // (refused: the helper runs without them)
  return job;
}

}  // namespace helper_job

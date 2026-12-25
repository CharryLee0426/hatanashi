#pragma once
// The parts of -HataSmoke that need no Unreal types, so Tools/QA can compile and run them without the engine.
#include "Hata/Run.h"

namespace hata::smoke {

struct DataFile { std::string path, text; };             // path is relative to Content/Data and uses '/'

Result CheckData(const std::vector<DataFile>& files);    // every file parses; run and narrative data also load
std::string SampleSave();                                // a save with every kind of field filled in
Result CheckReloadedSave(std::string_view reloaded);     // takes the bytes that came back from the disk

}  // namespace hata::smoke

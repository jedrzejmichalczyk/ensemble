// Who we are, for players and for whatever is written into files.
#pragma once

namespace sim {
extern const char* const kVersion;      // "0.2.0", raised with every release: project() in CMakeLists.txt
extern const char* const kBuild;        // the commit, or nothing if nobody knows
extern const char* const kRules;        // a fingerprint of everything that decides how a match goes
}  // namespace sim

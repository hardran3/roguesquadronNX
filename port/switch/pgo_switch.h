#pragma once

namespace rs64::pgo {
// In an RS64_PGO=generate build, start the periodic profile dump thread and write a final
// stream at stop(). In all other builds the calls do nothing.
void start();
void stop();
}

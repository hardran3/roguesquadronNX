// Diagnostic app-log capture for Switch. Build with -DRS64_HEAVY_DIAG=ON.
// Writes to stdout/stderr stay in RAM and are written to the normal log files once a second
// (and on exit), so a crash keeps the log up to about one second before the freeze.
#pragma once

namespace rs64::ramlog {
    void begin();
    void maybe_dump();
    void finish();
}

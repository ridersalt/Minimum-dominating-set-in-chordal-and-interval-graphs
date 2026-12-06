#include "../../algorithms/common/utils.hpp"

#include <windows.h>
#include <psapi.h>

#include "memory.hpp"

double peak_memory_mb() {
    PROCESS_MEMORY_COUNTERS pmc;
    error_if(!GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)), "cannot read process memory");
    return static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0);
}


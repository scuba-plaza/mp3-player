#include <ctime>

extern "C" std::time_t __wrap_mktime(std::tm*)
{
    return 0;
}

extern "C" std::tm* __wrap_localtime_r(const std::time_t*, std::tm* out)
{
    *out = std::tm{};
    out->tm_year = 80;
    out->tm_mday = 1;
    return out;
}

typedef struct {
    D input, missing, errors, output, bound;
} Stats;
typedef struct {
    Q input;
    D missing, errors;
    Q output;
    D bound;
} Stats2;
_Static_assert(sizeof(Stats) == 20 && sizeof(Stats2) == 32 &&
                   __builtin_offsetof(Stats2, output) == 16 &&
                   __builtin_offsetof(Stats2, bound) == 24,
               "MIB_UDPSTATS and MIB_UDPSTATS2");
API D GetUdpStatistics(Stats *);
API D GetUdpStatisticsEx(Stats *, D);
API D GetUdpStatisticsEx2(Stats2 *, D);

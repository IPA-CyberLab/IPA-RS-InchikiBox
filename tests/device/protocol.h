// A private, memory-only virtual device used by the two test PEs.
typedef unsigned int U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef unsigned char B;
typedef void *H;
#define API __declspec(dllimport)
enum {
    Type = 0x8021,
    // METHOD_BUFFERED, vendor device and function numbers.
    Inspect = (0x8021u << 16) | (1u << 14) | (0x800u << 2),
    Exchange = (0x8021u << 16) | (3u << 14) | (0x801u << 2)
};

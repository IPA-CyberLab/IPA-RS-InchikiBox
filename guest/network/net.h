// Private, fixed-size messages between the Windows service threads and
// the virtual network broker. No guest pointer is part of this ABI.
#include "../../tests/services/winsvc.h"
typedef unsigned char B;
typedef unsigned long long Q;
typedef struct {
    D number, argument, flags, bytes;
    char name[256];
} Request;
typedef struct {
    D value, detail;
} Reply;
typedef struct {
    H next;
    char *name;
    W type, length;
    D flags, ttl, reserved;
    union {
        B ip6[16];
        D address;
        char *host;
    } data;
} Record;
typedef struct {
    D address, index, mask, broadcast, fragment;
    W unused, flags;
} Address;
typedef struct {
    D count;
    Address rows[64];
} Addresses;
typedef struct Unicast {
    D length, flags;
    struct Unicast *next;
    B *addr;
    int bytes;
    D padding, origin, suffix, dad, valid, preferred, lease;
    B bits;
} Unicast;
typedef struct Adapter {
    D size, index;
    struct Adapter *next;
    H name;
    Unicast *unicast;
    H anycast, multicast, dns, suffix, description, label;
    B hardware[8];
    D phys, flags, mtu, type, status, index6;
} Adapter;
_Static_assert(__builtin_offsetof(Unicast, bits) == 56 && sizeof(Unicast) == 64, "unicast");
_Static_assert(sizeof(Request) == 272 && sizeof(Address) == 24, "network ABI");
_Static_assert(__builtin_offsetof(Record, data) == 32 && __builtin_offsetof(Adapter, status) == 104,
               "Windows ABI");
API int IbReceiveServiceRequest(H, Request *, D);
API int IbCompleteServiceRequest(H, D, D, D, D);
API Q GetTickCount64(void);
API D DnsQuery_A(const char *, W, D, void *, Record **, void *);
API void DnsFree(H, D);
API D GetIpAddrTable(Addresses *, D *, int);
API D GetAdaptersAddresses(D, D, H, Adapter *, D *);
enum {
    Dns,
    Routes,
    Profiles,
    AutoProxy,
#ifdef WITH_INSTALLER
    Installer,
#endif
    Count
};

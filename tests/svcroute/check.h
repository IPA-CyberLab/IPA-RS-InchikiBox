// Independent Windows service running from the session's package store.
typedef unsigned char B;
typedef struct Answer {
    struct Answer *next;
    W *name;
    W type, length;
    D flags, ttl, reserved;
    union {
        B v6[16];
        D v4;
    } address;
} Answer;
typedef struct {
    W family, port;
    D flow;
    B ip[16];
    D scope;
} EndPoint;
typedef struct {
    D level, cost, flags;
} Hint;
_Static_assert(sizeof(EndPoint) == 28 && __builtin_offsetof(Answer, address) == 32, "IP ABI");
API D DnsQuery_W(const W *, W, D, H, Answer **, H);
API void DnsFree(H, D);
API D GetBestInterface(D, D *);
API D GetBestInterfaceEx(EndPoint *, D *);
API D GetNetworkConnectivityHintForInterface(D, Hint *);
API int WinHttpDetectAutoProxyConfigUrl(D, W **);
static void query_network(void) {
    Answer *answer = 0;
    CHECK(!DnsQuery_W(L"localhost", 1, 0, 0, &answer, 0) && answer &&
          answer->type == 1 && answer->length == 4 && answer->ttl, 40);
    D ip = answer->address.v4;
    D index = 0;
    CHECK(ip == 0x0100007f && !GetBestInterface(ip, &index) && index == 1, 41);
    DnsFree(answer, 1);
    CHECK(!DnsQuery_W(L"localhost", 28, 0, 0, &answer, 0) && answer &&
          answer->type == 28 && answer->length == 16, 42);
    EndPoint dest = {.family = 23};
    for (D i = 0; i < 16; ++i)
        dest.ip[i] = answer->address.v6[i];
    DnsFree(answer, 1);
    D route = 0;
    CHECK(!GetBestInterfaceEx(&dest, &route) && route == index, 43);
    dest.ip[15] = 2;
    CHECK(GetBestInterfaceEx(&dest, &route) == 1003 && route == index, 44);
    Hint hint;
    CHECK(!GetNetworkConnectivityHintForInterface(index, &hint) && hint.level == 1, 45);
    CHECK(GetNetworkConnectivityHintForInterface(999, &hint) == 1168, 46);
    W *pac = 0;
    CHECK(!WinHttpDetectAutoProxyConfigUrl(3, &pac) && GetLastError() == 12180 && !pac, 47);
    mark('N');
}

// Windows x64 and Windows ARM64 both use LLP64.
typedef unsigned long D;
typedef unsigned short W;
typedef unsigned char B;
typedef unsigned long long S;
typedef void *H;
typedef struct {
    W version, high, limit, udp;
    void *vendor;
    char text[257], state[129];
} Data;
typedef struct {
    W family, port;
    D ip;
    B pad[8];
} Addr;
_Static_assert(sizeof(Data) == 408 && __builtin_offsetof(Data, text) == 16, "WSADATA");
_Static_assert(sizeof(S) == 8 && sizeof(Addr) == 16 && sizeof(D) == 4, "Winsock ABI");
#define API __declspec(dllimport)
#define BAD (~(S)0)
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
API __declspec(noreturn) void ExitProcess(D);
API W *GetCommandLineW(void);
API H CreateEventW(void *, int, int, const W *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API int WSAStartup(W, Data *);
API int WSACleanup(void);
API void WSASetLastError(int);
API int WSAGetLastError(void);
API S socket(int, int, int);
API int bind(S, const Addr *, int);
API int connect(S, const Addr *, int);
API int getsockname(S, Addr *, int *);
API int getpeername(S, Addr *, int *);
API int ioctlsocket(S, long, D *);
API int sendto(S, const char *, int, int, const Addr *, int);
API int recvfrom(S, char *, int, int, Addr *, int *);
API int send(S, const char *, int, int);
API int recv(S, char *, int, int);
API int closesocket(S);
API D htonl(D);
API D ntohl(D);
API W htons(W);
API W ntohs(W);
static Addr local(W port) {
    Addr target = {2, htons(port), htonl(0x7f000001), {0}};
    return target;
}

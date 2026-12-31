// Layout shared by AMD64 and ARM64 Windows. No SDK headers or host types.
typedef struct {
    Q luid;
    D index;
    unsigned char guid[16];
    W alias[257], description[257];
    D length;
    unsigned char current[32], permanent[32];
    D mtu, type, tunnel, medium, physical, access, direction;
    unsigned char flags;
    D oper, admin, media;
    unsigned char network[16];
    D connection;
    Q txSpeed, rxSpeed;
    Q in, inPackets, inOther, drops, inErrors, unknown, inBytes, inMulticast, inBroadcast;
    Q out, outPackets, outOther, outDrops, outErrors, outBytes, outMulticast, outBroadcast, queued;
} Interface;
typedef struct {
    D count;
    Interface rows[1];
} Interfaces;
_Static_assert(sizeof(Interface) == 1352 && __builtin_offsetof(Interface, mtu) == 1124 &&
                   __builtin_offsetof(Interface, in) == 1208 &&
                   __builtin_offsetof(Interfaces, rows) == 8,
               "Win64 MIB_IF_ROW2 / MIB_IF_TABLE2");
API D GetIfEntry2(Interface *);
API D GetIfEntry2Ex(D, Interface *);
API D GetIfTable2(Interfaces **);
API D GetIfTable2Ex(D, Interfaces **);
API void FreeMibTable(void *);
API D ConvertInterfaceLuidToGuid(const Q *, unsigned char *);
API D ConvertInterfaceLuidToIndex(const Q *, D *);
API D ConvertInterfaceLuidToAlias(const Q *, W *, Q);

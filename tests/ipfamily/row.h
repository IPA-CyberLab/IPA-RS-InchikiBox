typedef struct {
    W family;
    Q luid;
    D index, maxSize;
    Q identifier;
    D minInterval, maxInterval;
    unsigned char advertising, forwarding, weakSend, weakReceive, automatic, detection,
        managed, stateful, advertiseDefault;
    D discovery, dad, base, retransmit, pmtu, linkLocal, timeout, zones[16], prefix, metric, mtu;
    unsigned char connected, wake, neighbor, router;
    D reachable;
    unsigned char transmit, receive, disableDefault;
} FamilyRow;
typedef struct {
    D count;
    FamilyRow rows[1];
} FamilyTable;
_Static_assert(sizeof(FamilyRow) == 168 && __builtin_offsetof(FamilyRow, luid) == 8 &&
                   __builtin_offsetof(FamilyRow, discovery) == 52 &&
                   __builtin_offsetof(FamilyRow, metric) == 148 &&
                   __builtin_offsetof(FamilyRow, disableDefault) == 166 &&
                   __builtin_offsetof(FamilyTable, rows) == 8,
               "MIB_IPINTERFACE_ROW");
API void InitializeIpInterfaceEntry(FamilyRow *);
API D GetIpInterfaceEntry(FamilyRow *);
API D GetIpInterfaceTable(W, FamilyTable **);

typedef struct {
    D version;
    void (*fn)(void *);
    H cookie;
    D result;
    Process status;
    D change;
    H list;
} Request;
_Static_assert(sizeof(Request) == 80 && __builtin_offsetof(Request, list) == 72,
               "Win64 service notice");

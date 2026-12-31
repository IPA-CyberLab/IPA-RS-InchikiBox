// One synchronous operation at a time in a worker. These bounded
// scans never call a guest procedure, dispatch a message or yield the
// interpreter. Each initializes its own input before reading it. Only
// the layout used to paint a window may outlive its call, so the row
// index and the actual edit history stay separate.
enum { CrtPatternLimit = 65535, CchMax = 32768 };
typedef union {
    struct {
        u16 units[CrtPatternLimit], prefix[CrtPatternLimit];
    } pattern;
    struct {
        u16 joined[CchMax], result[CchMax];
    } paths;
    EditVersion draft;
    u8 version[65536];
} TextWork;
_Static_assert(sizeof(((TextWork *)0)->paths) <= sizeof(((TextWork *)0)->pattern),
               "bounded path scratch");
// Allocated after the fork. The broker and the cabinet decoder do not
// need a guest CRT or editor.
static TextWork *text_work;

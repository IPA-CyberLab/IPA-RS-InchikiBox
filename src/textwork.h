// One synchronous operation at a time in a worker. These three bounded
// scans never call a guest procedure, dispatch a message or yield the
// interpreter. Each initializes its own input before reading it. Only
// the layout used to paint a window may outlive its call, so the row
// index and the actual edit history stay separate.
enum { CrtPatternLimit = 65535 };
typedef union {
    struct {
        u16 units[CrtPatternLimit], prefix[CrtPatternLimit];
    } pattern;
    EditVersion draft;
    u8 version[65536];
} TextWork;
// Allocated after the fork. The broker and the cabinet decoder do not
// need a guest CRT or editor.
static TextWork *text_work;

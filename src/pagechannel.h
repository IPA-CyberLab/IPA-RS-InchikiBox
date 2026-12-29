// A private copy of one fixed interval, made from the launcher's input.
// The broker never chooses an offset from a PE header. All requests are
// relative to WindowBase. Only one alignment and one read per page.
enum { CodePage = 4096, CodePages = WindowSize / CodePage };
_Static_assert(FileBytes == (int)CodePage, "inline page transport");
typedef struct {
    const u8 *data;
    unsigned owner, bias, count;
    u8 sent[CodePages / 8];
} PageSource;
static PageSource code_source;

static void send_code(PageSource *source, unsigned owner, Message *m) {
    u32 bias = m->a, page = m->b;
    int requested = m->n == CodePage && !m->c && !m->value;
    m->error = 5;
    m->value = m->n = 0;
    if (!source->data || source->owner != owner || !requested || page >= CodePages ||
        bias >= CodePage || bias % 512 || (source->count && bias != source->bias) ||
        (source->sent[page / 8] & (1u << (page % 8))))
        return;
    memcpy(m->data, source->data + bias + page * CodePage, CodePage);
    source->sent[page / 8] |= 1u << (page % 8);
    source->bias = bias;
    source->count++;
    m->n = CodePage;
    m->error = 0;
    m->value = 1;
}

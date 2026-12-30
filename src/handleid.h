// All guest object references fit in a positive aligned 32-bit value.
// Reuse ranges are disjoint from each other, compact numbers, USER/GDI
// handles and the wait protocol's internal thread tokens.
enum {
    TagStep = 4 * OpenCount,
    TagSpan = 0x04000000,
    ReusedBase = 0x41000000,
    ReusedEnd = ReusedBase + TagSpan,
    KeyTags = ReusedEnd,
    ServiceTags = KeyTags + TagSpan,
    DeviceTags = ServiceTags + TagSpan,
    LogTags = DeviceTags + TagSpan
};
_Static_assert(TagSpan % TagStep == 0 && LogTags + TagSpan <= 0x7fffffff, "tag allocation");
static unsigned number_index(u64 value, u32 first, u32 base) {
    if (value & 3)
        return OpenCount;
    if (value - first < TagStep)
        return (value - first) / 4;
    if (value - base < TagSpan)
        return (value - base) % TagStep / 4;
    return OpenCount;
}
static u32 tagged_number(unsigned i, u32 first, const u32 *tags) {
    return (tags[i] ? tags[i] : first) + 4 * i;
}
static int can_reuse(u32 tag, u32 base) {
    return tag < base + TagSpan - TagStep;
}
// Caller has checked capacity and finished every fallible precondition.
// The high water mark includes unused holes in a child's inherited table.
static u32 issue_number(unsigned i, u32 first, u32 base, unsigned *count, u32 *tags) {
    if (i >= *count)
        *count = i + 1;
    else
        tags[i] = tags[i] ? tags[i] + TagStep : base;
    return tagged_number(i, first, tags);
}

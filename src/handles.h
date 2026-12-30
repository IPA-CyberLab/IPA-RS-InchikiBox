static u32 handle_tags[Clients][OpenCount];
static int object_number(u64 number) {
    return number_index(number, FirstFile, ReusedBase) < OpenCount;
}
static u32 handle_number(unsigned owner, unsigned index) {
    return tagged_number(index, FirstFile, handle_tags[owner]);
}
static int handle_live(const Handle *h) {
    return h->file || h->sync || h->section || h->completion || h->port || h->pipe ||
           h->packet || h->tasks.kinds || h->security;
}
static Handle *lookup(unsigned owner, u64 number) {
    unsigned index = number_index(number, FirstFile, ReusedBase);
    if (owner >= Clients || index >= opens[owner] || handle_number(owner, index) != number)
        return 0;
    Handle *h = handles[owner] + index;
    return handle_live(h) ? h : 0;
}
// Do not reserve a slot or advance a tag on a failed open. A pipe or a
// child must locate two (possibly non-adjacent) slots before committing.
static unsigned free_slot(unsigned owner, unsigned except) {
    for (unsigned i = opens[owner]; i < OpenCount; i++)
        if (i != except)
            return i;
    for (unsigned i = 0; i < opens[owner]; i++)
        if (i != except && !handle_live(&handles[owner][i]) &&
            can_reuse(handle_tags[owner][i], ReusedBase))
            return i;
    return OpenCount;
}
static u32 issue_handle(unsigned owner, unsigned index) {
    return issue_number(index, FirstFile, ReusedBase, &opens[owner], handle_tags[owner]);
}
// One cursor belongs to an open file description, including its directory
// enumeration. Copies can outlive the original slot or its whole process.
#ifdef IB_SESSION_IN_BROKER
static FileCursor *positions;
#else
static FileCursor positions[Clients * OpenCount];
#endif
static FileCursor *free_cursor(void) {
    for (unsigned i = 0; i < Clients * OpenCount; i++)
        if (!positions[i].refs)
            return positions + i;
    return 0;
}

// At most one complete, validated input record leaves each step.
typedef struct {
    u8 key[4];
    unsigned partial, held, last_slot;
} ViewerInput;
static int detach_viewer(int client, unsigned ready, const u8 *sending, unsigned *offset,
                         int workspace, ViewerInput *state, u8 *outgoing, unsigned *queued) {
    if (ready == Output) {
        long n = io(SendTo, client, sending + *offset, FrameSize - *offset);
        if (n > 0) {
            *offset += n;
            return 0;
        }
        if (n == -11)
            return 0;
    }
    // poll observed the socket before send. A short-lived viewer can
    // have sent its last keystrokes and closed in between. Even on EPIPE
    // or hangup, drain complete records before cancelling the connection.
    unsigned need = state->partial ? input_size(state->key[0]) : 2;
    long n = io(Read, client, state->key + state->partial, need - state->partial);
    if (n <= 0)
        return n != -11 || !(ready & Input);
    state->partial += n;
    if (state->partial != input_size(state->key[0]))
        return 0;
    if (!valid_layout_record(state->key, workspace))
        return 1;
    memcpy(outgoing, state->key, state->partial);
    *queued = state->partial;
    state->partial = 0;
    if (*queued == 4 && state->key[0] < TextRecord) {
        if (!state->held)
            state->last_slot = state->key[0];
        switch (pointer_action(state->key)) {
        case LeftDown:
            state->held |= 1;
            break;
        case LeftUp:
            state->held &= ~1u;
            break;
        case RightDown:
            state->held |= 2;
            break;
        case RightUp:
            state->held &= ~2u;
            break;
        case CancelPointer:
            state->held = 0;
            break;
        }
    }
    return 0;
}

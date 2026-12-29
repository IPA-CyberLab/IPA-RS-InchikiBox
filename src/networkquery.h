#pragma once
// A service can call the underlying local APIs itself without recursively
// issuing a second request to its own dispatcher.
static int delegated_network(void) {
    return (network_services && process_id == guest_pid(0)) ||
           (boot_network && process_id == guest_pid(2));
}
static u32 network_query(u32 slot, u32 value, u32 flags, u32 *out) {
    Message m = {.op = NetworkQuery, .a = slot, .b = value, .c = flags};
    u32 code = rpc(&m);
    if (!code)
        *out = m.a;
    return code;
}

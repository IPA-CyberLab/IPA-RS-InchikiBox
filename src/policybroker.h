// A session-only account policy, separate from Linux and from the live
// privileges of an existing token. An application can read its directory.
// Only a running, separately selected, transient service can edit this copy.
enum {
    PolicyOpen,
    PolicyClose,
    PolicyListAccounts,
    PolicyListRights,
    PolicyAdd,
    PolicyRemove,
    PolicyInspect,
    PolicyView = 1,
    PolicyCreate = 0x10,
    PolicyLookup = 0x800,
    PolicyBadHandle = 0xc0000008u,
    PolicyInvalid = 0xc000000du,
    PolicyDenied = 0xc0000022u,
    PolicyNoMemory = 0xc0000017u,
    PolicyMissing = 0xc0000034u,
    PolicyBadSid = 0xc0000078u,
    PolicyNoRight = 0xc0000060u,
    PolicyEnd = 0x8000001au,
    PolicyUnsupported = 0xc00000bbu,
    PolicyLogons = 10,
    PolicyRights = 22
};
static const unsigned policy_kinds[] = {39, 28, 26, 22, 23, 24, 1, 27, 11};
enum { PolicyUsers = sizeof policy_kinds / sizeof policy_kinds[0] };
static u32 policy_masks[PolicyUsers] = {[0] = 1 | (1u << PolicyLogons)};
static int policy_editor(unsigned owner) {
    return owner == 1 && service_mode && !device_mode && !persistent_service && !network_services &&
           !system_services && !machine_install() && !service_group.count && scm.released &&
           scm.registered && scm.status[1] == ServiceRunning;
}
static u32 policy_request(unsigned owner, Message *m) {
    unsigned command = m->a, index = m->b, mask = m->c, bytes = m->n;
    u64 handle = m->value;
    m->n = m->value = m->b = m->c = 0;
    if (owner >= clients || bytes || m->inherit)
        return PolicyInvalid;
    if (command == PolicyOpen) {
        if (handle || mask || !index)
            return PolicyInvalid;
        unsigned allowed = PolicyView | PolicyLookup | (policy_editor(owner) ? PolicyCreate : 0);
        if (index & ~allowed)
            return PolicyDenied;
        unsigned slot = free_slot(owner, OpenCount);
        if (slot == OpenCount)
            return PolicyNoMemory;
        handles[owner][slot] = (Handle){.security = HandlePolicy, .granted = index};
        m->value = issue_handle(owner, slot);
        return 0;
    }
    Handle *p = lookup(owner, handle);
    if (!p || p->security != HandlePolicy)
        return PolicyBadHandle;
    if (command == PolicyClose) {
        if (index || mask)
            return PolicyInvalid;
        release(p);
        return 0;
    }
    if (command == PolicyInspect) {
        if (index || mask)
            return PolicyInvalid;
        return p->granted & PolicyView ? 0 : PolicyDenied;
    }
    if (!(p->granted & PolicyLookup))
        return PolicyDenied;
    if (command == PolicyListAccounts) {
        if (!(p->granted & PolicyView))
            return PolicyDenied;
        if (index || mask >= (1u << PolicyRights) || (mask & (mask - 1)))
            return PolicyInvalid;
        for (unsigned i = 0; i < PolicyUsers; i++)
            if (policy_masks[i] && (!mask || (policy_masks[i] & mask)))
                m->b |= 1u << i;
        return m->b ? 0 : PolicyEnd;
    }
    if (index >= PolicyUsers || mask >= (1u << PolicyRights))
        return PolicyInvalid;
    u32 current = policy_masks[index];
    if (command == PolicyListRights) {
        if (mask)
            return PolicyInvalid;
        m->b = current;
        return current ? 0 : PolicyMissing;
    }
    if (command != PolicyAdd && command != PolicyRemove)
        return PolicyInvalid;
    if (!policy_editor(owner))
        return PolicyDenied;
    if (command == PolicyAdd) {
        if (!mask)
            return PolicyInvalid;
        if (!current && !(p->granted & PolicyCreate))
            return PolicyDenied;
        policy_masks[index] = current | mask;
    } else {
        if (!current)
            return PolicyMissing;
        if (mask & ~current)
            return PolicyNoRight;
        policy_masks[index] = mask ? current & ~mask : 0;
    }
    return 0;
}

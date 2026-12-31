// COM carries the first three fields little-endian. The last eight
// bytes are printed in memory order. Do not cast a guest pointer to GUID.
enum {
    BadComClass = 0x800401f3u,
    BadComInterface = 0x800401f4u,
    ComWriteRegistry = 0x80040151u,
    ComNoMemory = 0x8007000eu,
    ComPointer = 0x80004003u,
    ComArgument = 0x80070057u
};
#include "guidparse.h"
static u32 com_progid(const u16 *name, unsigned bytes, ComGuid *id) {
    // A user registration can map a name to an ID, never to a Linux
    // command, a PE path or a host COM object.
    u8 value[ValueBytes];
    unsigned size;
    int missing;
    u32 saved = last_error;
    int found = class_lookup((const u8 *)name, bytes, ClassClsid, value, &size, &missing);
    u32 status = last_error;
    last_error = saved;
    if (found)
        return com_parse_id(value, size, id) ? 0 : BadComClass;
    if (!missing)
        return status == 13 || status == NoAssociation ? BadComClass : 0x80070000u | status;
    if (account_equal(name, bytes / 2, u"Shell.Application")) {
        static const u16 shell[] = u"{13709620-C279-11CE-A49E-444553540000}";
        return com_parse_id((const u8 *)shell, sizeof shell - 2, id) ? 0 : BadComClass;
    }
    // No OLE 1 compatibility server is installed to persist a new class.
    return ComWriteRegistry;
}
static u32 com_id_api(unsigned api, const u64 *a) {
    ComGuid id = {0};
    if (api == ApiCLSIDFromString || api == ApiIIDFromString || api == ApiCLSIDFromProgID) {
        if (!a[1])
            return ComArgument;
        u64 p = a[0];
        u32 status = 0;
        if (p) {
            u16 text[NameUnits + 1];
            unsigned bytes = 0;
            if (!guest_text(&p, 1, (u8 *)text, 2 * NameUnits, &bytes) || !bytes)
                status = BadComClass;
            else if (api == ApiCLSIDFromProgID || (api == ApiCLSIDFromString && text[0] != '{'))
                status = com_progid(text, bytes, &id);
            else if (!com_parse_id((const u8 *)text, bytes, &id))
                status = api == ApiIIDFromString ? BadComInterface : BadComClass;
        } else if (api == ApiCLSIDFromProgID)
            status = ComArgument;
        if (status)
            return status;
        memcpy(access_at(a[1], sizeof id, W), id.data, sizeof id);
        return 0;
    }
    int direct = api == ApiStringFromGUID2;
    if (!a[0] || !a[1])
        return direct ? 0 : ComArgument;
    if (direct && (int)(u32)a[2] < ComGuidChars + 1)
        return 0;
    memcpy(id.data, access_at(a[0], sizeof id, R), sizeof id);
    u16 text[ComGuidChars + 1];
    com_print_id(&id, text);
    if (direct) {
        memcpy(access_at(a[1], sizeof text, W), text, sizeof text);
        return ComGuidChars + 1;
    }
    if (api != ApiStringFromCLSID && api != ApiStringFromIID)
        return ComArgument;
    access_at(a[1], 8, W);
    u64 output = task_alloc(sizeof text);
    if (!output)
        return ComNoMemory;
    memcpy(access_at(output, sizeof text, W), text, sizeof text);
    save(a[1], 8, output);
    return 0;
}

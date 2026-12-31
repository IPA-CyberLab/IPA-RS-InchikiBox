// Build-only authoring of a compressed, per-machine PE fixture.
// All inputs are pinned self-authored service or application images.
#undef PRODUCT_NAME
#undef PACKAGE_X64
#undef PACKAGE_A64
#undef PRODUCT_X64
#undef PRODUCT_A64
#ifdef SESSION_SERVICE
#define PRODUCT_NAME "InchikiBox Session Service"
#define PRODUCT_X64 "{6C11DC17-15C4-4C56-ADBB-919E91500E84}"
#define PRODUCT_A64 "{F9D13584-434D-425C-8834-670008E64BB9}"
#elif defined(SERVICE_PANEL)
#define PRODUCT_NAME "InchikiBox Service Panel"
#define PRODUCT_X64 "{88376215-38F0-4550-BB8F-02CA3E95C270}"
#define PRODUCT_A64 "{04C4E254-11FC-4B7A-AD30-E159FA871DC6}"
#elif defined(SERVICE_CLIENT)
#define PRODUCT_NAME "InchikiBox Service Monitor"
#define PRODUCT_X64 "{F06D60DC-573C-46DA-8094-0E1DB12406BA}"
#define PRODUCT_A64 "{CD25DC38-3251-4C1F-BDA5-2F2DF2259755}"
#elif defined(SERVICE_COMMAND)
#define PRODUCT_NAME "InchikiBox Service Command"
#define PRODUCT_X64 "{2070B784-A774-4219-9220-9FD54FDCA013}"
#define PRODUCT_A64 "{B22DF0FF-D16F-45C5-A785-EBAFBF16CA85}"
#define PACKAGE_X64 "{84E48CD7-7AFF-4D5C-83FC-3D5FBE397B93}"
#define PACKAGE_A64 "{252C20DB-0B7A-4E8D-A97E-90A45DD538DE}"
#elif defined(FORMATTED_SERVICE)
#define PRODUCT_NAME "InchikiBox Service Labels"
#define PRODUCT_X64 "{05049D71-7B81-4C5F-9371-90CA18ACE934}"
#define PRODUCT_A64 "{9977D0AF-914E-41D4-9C5D-8266F8AC5F30}"
#define PACKAGE_X64 "{31632A05-F5B2-4335-B1FC-05E7BC936996}"
#define PACKAGE_A64 "{8B6FDE29-84CC-4E69-9AE5-8C37FBB43DD8}"
#elif defined(CONTROL_ARGUMENTS)
#define PRODUCT_NAME "InchikiBox Service Arguments"
#define PRODUCT_X64 "{7CCD3336-13BC-4CA1-B961-AC8768756A3A}"
#define PRODUCT_A64 "{E06BBE0A-6949-42F7-98C0-1D2283BB480C}"
#define PACKAGE_X64 "{8EB0CB36-E9F7-42BF-A1BA-A4427466F2B3}"
#define PACKAGE_A64 "{ECE471AF-751C-4792-B4F7-FF181C600816}"
#elif defined(ASYNC_JOB)
#define PRODUCT_NAME "InchikiBox Async Service"
#define PRODUCT_X64 "{A2DB4503-A856-440D-AF26-4FA66A0F164C}"
#define PRODUCT_A64 "{BC5FBA32-3729-4A51-BAA9-F8186A9A1484}"
#define PACKAGE_X64 "{CFAC8918-B0FA-44A1-94B7-ACA663C2100C}"
#define PACKAGE_A64 "{847221A6-4C6B-4D25-8D26-53E317410CD0}"
#elif defined(LOCAL_JOB)
#define PRODUCT_NAME "InchikiBox Local Service"
#define PRODUCT_X64 "{AC75D47B-7421-4659-8022-2C6AD89D60B1}"
#define PRODUCT_A64 "{045689E2-0565-4FE7-A5E9-BFEB062679CE}"
#define PACKAGE_X64 "{FA934923-91FE-4030-B0DF-617932EB2605}"
#define PACKAGE_A64 "{B216D731-ADFB-4412-AEA1-9F7F56739BA6}"
#elif defined(ROUTE_JOB)
#define PRODUCT_NAME "InchikiBox Network Client"
#define PRODUCT_X64 "{CA3F097B-2C9F-413F-A866-4A618DB798F1}"
#define PRODUCT_A64 "{AC0E39E4-F006-4292-99F9-A66B03775C7F}"
#define PACKAGE_X64 "{B68762AC-971C-45E3-A282-849873C23D36}"
#define PACKAGE_A64 "{5C37C340-7C3F-4010-9190-DDCAACFB8F69}"
#elif defined(SERVICE_CHECK) && (!defined(START_SERVICE) || defined(SCHEDULE_TEST))
// The scheduled callback checks this product identity on both sides
// of service startup. Each installation script has its own PackageCode.
#define PRODUCT_NAME "InchikiBox Service Dependencies"
#define PRODUCT_X64 "{805A3353-E221-4128-9AD9-FCBA080EF146}"
#define PRODUCT_A64 "{FC7CCCA8-057A-4327-BC5B-B63AECBB4544}"
#elif defined(REQUIRED_SERVICES)
#define PRODUCT_NAME "InchikiBox Required Services"
#define PRODUCT_X64 "{6F5D4758-B0D4-4D2C-80D5-795549ECCF89}"
#define PRODUCT_A64 "{82FCF609-A281-4763-9434-9C54802B891B}"
#define PACKAGE_X64 "{53DAFEA0-E46E-4D98-9E2C-51814786293F}"
#define PACKAGE_A64 "{D9F4E46B-CD1C-4A1B-B1D8-BC2BC8D4F411}"
#elif defined(START_SERVICE) && defined(SERVICE_CHECK)
#define PRODUCT_NAME "InchikiBox Startup and Dependencies"
#define PRODUCT_X64 "{11143F36-689D-46B9-BCF3-E6D180A9C243}"
#define PRODUCT_A64 "{DE96B309-2310-40C0-BBA3-BBDCDCE8F9F8}"
#elif defined(START_SERVICE)
#define PRODUCT_NAME "InchikiBox Service Startup"
#define PRODUCT_X64 "{6BC53419-5F9B-4DB6-BB2F-AB1C694A588D}"
#define PRODUCT_A64 "{6462D9F4-DA17-4C39-B38D-375B6EF53048}"
#define PACKAGE_X64 "{741444DA-4676-4301-8C0B-93FD8E220CE3}"
#define PACKAGE_A64 "{E651E726-7F91-40B3-BBDD-01637AA94412}"
#elif defined(TENANT_ACTION)
#define PRODUCT_NAME "InchikiBox Session Service"
#define PRODUCT_X64 "{35B9CF04-BCE7-4AA5-8C90-1F5385E8FCA7}"
#define PRODUCT_A64 "{25363AE9-CB3F-4EE2-B621-AB0B18C1C2BB}"
#elif defined(PATH_APPLICATION)
#define PRODUCT_NAME "InchikiBox Addition on Path"
#define PRODUCT_X64 "{7C48A8A9-A335-44AA-9FF4-27C94783B92D}"
#define PRODUCT_A64 "{18D03814-81A6-42D2-A6BC-CDBBBF47DEA7}"
#elif defined(MATH_APPLICATION)
#define PRODUCT_NAME "InchikiBox Addition"
#define PRODUCT_X64 "{F6E953F2-A323-41CB-AA14-A9CD27439024}"
#define PRODUCT_A64 "{EC20B7AD-8041-4FBB-8096-3D255BC6425C}"
#elif defined(NOTE_APPLICATION)
#define PRODUCT_NAME "\x83\x81\x83\x82\x92\xa0" // メモ帳
#define PRODUCT_X64 "{31A3CA39-ACEF-4DD9-B18C-243CD62E5367}"
#define PRODUCT_A64 "{2DAB3ECF-577D-4963-8131-AFEDA801AB8A}"
#elif defined(MAINTAIN_APPLICATION)
#define PRODUCT_NAME "InchikiBox Maintenance"
#define PRODUCT_X64 "{2960DD64-A93B-40DE-A48C-4EE9FEA0EB99}"
#define PRODUCT_A64 "{D07CF37C-5207-48ED-85B6-4221037620C2}"
#elif defined(LINK_APPLICATION)
#define PRODUCT_NAME "InchikiBox Link Application"
#define PRODUCT_X64 "{CAE04858-FC2B-4B27-B07B-E9BBD5507868}"
#define PRODUCT_A64 "{65F9A6B3-FBA7-4AE4-AAB5-2A0C243EE080}"
#elif defined(REGISTER_PRODUCT)
#define PRODUCT_NAME "InchikiBox Machine Product"
#define PRODUCT_X64 "{B14D613C-6988-47D0-A049-5032302966CF}"
#define PRODUCT_A64 "{3B3EB349-A61A-442D-9880-6D120F3621ED}"
#define PACKAGE_X64 "{EB7126CD-8FB4-4BEE-84C4-C3CDA02FA2B9}"
#define PACKAGE_A64 "{AF5FD90D-DD90-418C-A7A3-77257A117890}"
#else
#define PRODUCT_NAME "InchikiBox Service"
#define PRODUCT_X64 "{5F2A90FA-8CDF-47CE-94D8-BB8EE01CAD3C}"
#define PRODUCT_A64 "{28F22C4B-0BA3-4E74-ACD7-0711D1902A6F}"
#define PACKAGE_X64 "{FC2598B0-B5F4-4077-96E8-AB52DB357491}"
#define PACKAGE_A64 "{2668FF94-A5B6-4BBE-823F-FFF7D42338AA}"
#endif
#define FIXTURE_WORD 2
#define FIXTURE_CABINET "#Job.cab"
// One more byte distinguishes EOF from overflow.
#ifdef SESSION_SERVICE
static u8 service_data[11264 + 1];
#elif defined(SERVICE_PANEL)
static u8 service_data[10752 + 1];
#elif defined(NOTE_APPLICATION) || defined(SERVICE_CLIENT)
static u8 service_data[8704 + 1];
#else
static u8 service_data[6144 + 1];
#endif
#ifdef SERVICE_CLIENT
static unsigned client_bytes;
#endif
static unsigned service_bytes;
static const char *read_service(int arm) {
    for (;;) {
        REQUIRE(service_bytes < sizeof(service_data));
        unsigned limit = sizeof(service_data);
#ifdef PAIR_DLL
        // The regular service image is followed by two independent DLLs.
        limit = arm ? 4608 : 4096;
        if (service_bytes == limit)
            break;
#endif
        long n = call(Read, 0, service_data + service_bytes, limit - service_bytes);
        REQUIRE(n >= 0);
        if (!n)
            break;
        service_bytes += n;
    }
#ifdef SERVICE_PANEL
    client_bytes = arm ? 6144 : 6656;
#ifdef SESSION_SERVICE
    REQUIRE(service_bytes == 4608 + client_bytes);
    return "4608";
#else
    REQUIRE(service_bytes == 4096 + client_bytes);
    return "4096";
#endif
#elif defined(SERVICE_CLIENT)
    client_bytes = 3072;
    REQUIRE(service_bytes == (arm ? 4608u : 4096u) + client_bytes);
    return arm ? "4608" : "4096";
#elif defined(MATH_APPLICATION)
    (void)arm;
    REQUIRE(service_bytes == 2 * 2048u);
    return "2048";
#elif defined(NOTE_APPLICATION)
    REQUIRE(service_bytes == (arm ? 8704u : 8192u));
    return arm ? "8704" : "8192";
#elif defined(LINK_APPLICATION)
    (void)arm;
    REQUIRE(service_bytes == 3584u);
    return "3584";
#elif defined(CONTROL_ARGUMENTS)
    (void)arm;
    REQUIRE(service_bytes == 4608u);
    return "4608";
#elif defined(ASYNC_JOB)
    (void)arm;
    REQUIRE(service_bytes == 6144u);
    return "6144";
#elif defined(LOCAL_JOB)
    (void)arm;
    REQUIRE(service_bytes == 5120u);
    return "5120";
#elif defined(ROUTE_JOB)
    REQUIRE(service_bytes == (arm ? 5632u : 5120u));
    return arm ? "5632" : "5120";
#else
    REQUIRE(service_bytes == (arm ? 4608u : 4096u));
    return arm ? "4608" : "4096";
#endif
}
static void make_cabinet(void) {
    Stream *s = stream(FIXTURE_CABINET);
    // One folder. Encode the complete file sequence as a single
    // final uncompressed RFC 1951 block inside an MSZIP packet.
    append(s, 44);
    u8 *h = s->bytes;
    encode(h, 4, 0x4643534d);
    encode(h + 16, 4, 44);
    h[24] = 3;
    h[25] = h[26] = h[28] = h[32] = h[40] = h[42] = 1;
#ifdef SERVICE_CLIENT
    number(s, 4, service_bytes - client_bytes);
#elif defined(MATH_APPLICATION)
    number(s, 4, 2048);
#else
    number(s, 4, service_bytes);
#endif
    number(s, 4, 0);
    number(s, 2, 0);
    number(s, 2, 0x5821);
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, "First", 6);
#if defined(MATH_APPLICATION) || defined(SELECTED_CLIENT) || defined(SERVICE_CLIENT)
    h[28] = 2;
#ifdef SERVICE_CLIENT
    number(s, 4, client_bytes);
    number(s, 4, service_bytes - client_bytes);
#elif defined(MATH_APPLICATION)
    number(s, 4, 2048);
    number(s, 4, 2048);
#else
    // One MSZIP block crosses the selection boundary. Only selected
    // members contribute bytes to the compact installed archive.
    number(s, 4, 11);
    number(s, 4, service_bytes);
#endif
    number(s, 2, 0);
    number(s, 2, 0x5821);
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, "Second", 7);
#ifdef SELECTED_CLIENT
    REQUIRE(service_bytes + 11 <= sizeof(service_data));
    memcpy(service_data + service_bytes, "hello guest", 11);
    service_bytes += 11;
#endif
#endif
    encode(h + 36, 4, s->size);
    number(s, 4, 0);
    number(s, 2, service_bytes + 7);
    number(s, 2, service_bytes);
    bytes(s, "CK\001", 3);
    number(s, 2, service_bytes);
    number(s, 2, service_bytes ^ 0xffffu);
    encode(h + 8, 4, s->size + service_bytes);
}
static unsigned service_pack(Stream *s, unsigned start) {
    unsigned n = s->size + service_bytes;
    unsigned last = start + (n + 511) / 512;
    REQUIRE(n >= 4096 && last <= 128 && (1 + last) * 512 <= sizeof(file));
    s->start = start;
    u8 *dest = file + (start + 1) * 512;
    memcpy(dest, s->bytes, s->size);
    memcpy(dest + s->size, service_data, service_bytes);
    s->size = n;
    for (unsigned i = start; i < last; i++)
        encode(file + 512 + 4 * i, 4, i + 1 == last ? ~1u : i + 1);
    return last;
}

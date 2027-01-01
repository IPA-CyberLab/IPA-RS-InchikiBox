#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/broker.h"
static _Noreturn void fail(const char *s, u64 value) {
    say(s);
    hex(value);
    quit(254);
}
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 251);                                                                \
    } while (0)
static void append(Message *m, const u16 *from, const u16 *to, u32 size) {
    unsigned a = 0, b = 0;
    while (from && from[a])
        a++;
    while (to[b])
        b++;
    u8 *p = m->data + m->n;
    encode(p, 2, a * 2);
    encode(p + 2, 2, b * 2);
    encode(p + 4, 4, size);
    if (a)
        memcpy(p + 8, from, 2 * a);
    memcpy(p + 8 + 2 * a, to, 2 * b);
    m->n += 8 + 2 * (a + b);
    m->b++;
}
static Message batch(void) {
    Message m = {.op = DeployFiles, .a = 52, .c = 1};
    append(&m, 0, u"Docs", 0);
    append(&m, u"A", u"Docs\\First", 4);
    return m;
}
static void content(Message *m, const u16 *dest) {
    unsigned old = m->n;
    append(m, 0, dest, 4);
    encode(m->data + old, 2, DeployInline);
    encode(m->data + m->n, 4, 0x65432100);
    m->n += 4;
}
static void unchanged(void) {
    CHECK(!state_dirty && file_count == 1 && last_file_index == 9 && volume_used == 4);
    CHECK(files[0].length == 4 && decode(files[0].bytes, 4) == 0x12345678);
    CHECK(!files[1].name.ch[0] && !files[2].name.ch[0]);
}
static void check_staged_service(void) {
    static const u8 ref[] = {13, 32, 75, 0, 46, 7};
    Approval a = {.reference = ref, .name = {{'J'}}, .bytes = sizeof ref};
    MemoryFile f = {.name = a.name, .archive = 4, .length = sizeof ref};
    ServiceComparison *p = &staged_service;
    CHECK(!start_comparison(p, &a, &f, 2));
    CHECK(!start_comparison(p, &a, &f, 8));
    f.archive = 0;
    CHECK(!start_comparison(p, &a, &f, 11));
    f.archive = 4;
    f.name.ch[0] = 'K';
    CHECK(!start_comparison(p, &a, &f, 11));
    f.name = a.name;
    a.bytes = f.length - 1;
    CHECK(!start_comparison(p, &a, &f, 11));
    a.bytes = f.length = LargeExeLimit + 1;
    CHECK(!start_comparison(p, &a, &f, 2 * LargeExeLimit));
    a.bytes = f.length = sizeof ref;
    a.reference = 0;
    CHECK(!start_comparison(p, &a, &f, 11));
    a.reference = ref;
    // Irrelevant bytes before and after, crossing the start and end of the file.
    u8 row[] = {4, 3, 2, 13, 32, 75, 0, 46, 7, 1, 2};
    CHECK(start_comparison(p, &a, &f, 9));
    CHECK(!compare_row(p, &a, 0, row, 0));
    CHECK(!compare_row(p, &a, 0, row, ArchivePage + 1));
    CHECK(compare_row(p, &a, 0, row, 3) && !p->compared);
    CHECK(!compare_row(p, &a, 4, row + 4, 3));
    CHECK(compare_row(p, &a, 0, row, 5) && p->compared == 2);
    CHECK(!compare_row(p, &a, 0, row, 5) && p->compared == 2);
    CHECK(!compared_service(p, &f));
    CHECK(compare_row(p, &a, 5, row + 5, 6) && compared_service(p, &f));
    CHECK(compare_row(p, &a, 9, row + 9, 2) && compared_service(p, &f));
    f.archive++;
    CHECK(!compared_service(p, &f));
    f.archive--;
    f.length--;
    CHECK(!compared_service(p, &f));
    f.length++;
    for (unsigned i = 3; i < 9; ++i) {
        row[i] ^= 0x80;
        CHECK(start_comparison(p, &a, &f, sizeof row));
        CHECK(compare_row(p, &a, 0, row, 6));
        CHECK(compare_row(p, &a, 6, row + 6, 5));
        CHECK(p->compared == sizeof ref && !compared_service(p, &f));
        row[i] ^= 0x80;
    }
    clear_archive();
    CHECK(!p->compared && !p->length && !p->difference && !compared_service(p, &f));
}
static void check_package_budget(void) {
    clients = 1;
    CHECK(!package_budget(0, 512));
    check_media = 1;
    CHECK(!package_budget(0, 0));
    CHECK(!package_budget(0, VolumeBytes + 1));
    CHECK(!package_budget(1, VolumeBytes));
    clients = 2;
    CHECK(!package_budget(0, VolumeBytes));
    clients = 1;
    CHECK(!package_bytes && !package_calls);
    for (unsigned i = 0; i < PackageBytes / VolumeBytes; i++)
        CHECK(package_budget(0, VolumeBytes));
    CHECK(package_bytes == PackageBytes && !package_budget(0, 1));
    package_bytes = package_calls = 0;
    for (unsigned i = 0; i < PackageCalls; i++)
        CHECK(package_budget(0, 1));
    CHECK(package_bytes == PackageCalls && !package_budget(0, 1));
    package_bytes = package_calls = check_media = 0;
    action_reads = 1;
    action_credit = 1024;
    CHECK(!package_budget(1, 32) && seal_action_media(1) == 5);
    clients = 2;
    CHECK(!package_budget(0, 1) && !package_budget(1, 0) && !package_budget(1, 1025));
    CHECK(!package_bytes && !package_calls && seal_action_media(0) == 5);
    CHECK(package_budget(1, 768) && !package_budget(1, 257) && action_credit == 256);
    CHECK(!seal_action_media(1) && !action_reads && !action_credit);
    CHECK(!package_budget(1, 1) && seal_action_media(1) == 5);
    clients = 3;
    action_reads = 1;
    action_credit = 64;
    CHECK(!package_budget(1, 1) && seal_action_media(1) == 5);
    start_installed = 1;
    CHECK(!package_budget(0, 1) && !package_budget(2, 1) && seal_action_media(2) == 5);
    CHECK(package_budget(1, 64) && !action_credit && !package_budget(1, 1));
    CHECK(!seal_action_media(1) && !action_reads && seal_action_media(1) == 5);
    action_reads = 1;
    action_credit = 64;
    clients = 2;
    CHECK(!package_budget(1, 1) && seal_action_media(1) == 5);
    action_reads = action_credit = start_installed = 0;
    CHECK(!action_inspection_allowed(0, Diagnostic));
    action_reads = inspect_action = 1;
    action_credit = 64;
    CHECK(!action_inspection_allowed(0, ReadMedia));
    clients = 1;
    for (unsigned op = 0; op < 512; op++) {
        CHECK(action_inspection_allowed(0, op) ==
              (op == Diagnostic || op == ReadMedia || op == ReadPackage || op == SealActionMedia));
        CHECK(!action_inspection_allowed(1, op) && !action_inspection_allowed(2, op));
    }
    CHECK(!package_budget(1, 1) && !package_budget(0, 65) && seal_action_media(2) == 5);
    CHECK(package_budget(0, 64) && !package_budget(0, 1));
    CHECK(!seal_action_media(0) && !action_reads && seal_action_media(0) == 5);
    for (unsigned op = 0; op < 512; op++)
        CHECK(action_inspection_allowed(0, op) == (op == Diagnostic));
    inspect_action = 0;
    package_bytes = package_calls = clients = 0;
}
static void product_registry(Message source, const ProductRecord *sample) {
    static Registry data;
    Registry *prior = registry;
    registry = &data;
    RegEdit edit = {.root = 2, .key = {u"Software\\Vendor"}, .value = {u"Bin"},
                    .type = 4, .size = 4, .data = {57}};
    RegBatch changes = {0};
    CHECK(product_reg_add(&changes, &edit));
    RegEdit read;
    for (unsigned n = 0; n < changes.n; n++) {
        unsigned pos = 0;
        CHECK(!product_reg_read(&read, changes.bytes, n, &pos));
    }
    ProductLink link = {.kind = LinkRegistry, .root = 2, .name = edit.key, .value = edit.value};
    CHECK(product_code(sample->fields + ProductId, link.code));
    ProductLinks links = {0};
    CHECK(product_link_add(&links, &link));
    Message m = source;
    u8 *p = m.data + m.n;
    product_link_encode(p, &links);
    m.n += product_link_size(&links);
    m.service_bytes += product_link_size(&links);
    CHECK(deploy_volume(&m) == 13); // unattached component
    product_reg_encode(p, &changes);
    u8 *q = p + product_reg_size(&changes);
    product_link_encode(q, &links);
    m.n += product_reg_size(&changes);
    m.service_bytes += product_reg_size(&changes);
    CHECK(deploy_volume(&m) == 5);
    memcpy(assigned_package, sample->fields[ProductPackage].ch, sizeof assigned_package);
    assigned_package[3] ^= 1;
    CHECK(deploy_volume(&m) == 1625);
    assigned_package[3] ^= 1;
    CHECK(!deploy_volume(&m));
    CHECK(!machine_saved(&edit.key) && !find_key(&edit.key));
    q[LinkHeader + 18] = 1;
    CHECK(deploy_volume(&m) == 13); // same path under a different hive
    q[LinkHeader + 18] = 2;
    p[RegBatchHeader + 1] = 7;
    CHECK(deploy_volume(&m) == 13);
    p[RegBatchHeader + 1] = 4;
    CHECK(!deploy_volume(&m));
    CHECK(!machine_saved(&edit.key) && !saved_product.fields[0].ch[0]);
    // Simulate a conflicting value newly visible at commit time.
    data.keys[1] = (RegistryKey){.path = machine_keys[1], .machine = 1, .children = 1};
    data.keys[2] = (RegistryKey){.path = edit.key, .machine = 1, .values = 1};
    data.values[0] = (RegistryValue){.key = 2, .name = edit.value, .type = 4, .size = 4};
    m.c = 1;
    CHECK(validate_volume(&m, 0) == 183 && !data.values[0].data[0]);
    CHECK(!saved_product.fields[0].ch[0]);
    edit.key = (Name){u"Software\\Microsoft\\Example"};
    CHECK(!product_reg_add(&changes, &edit));
    edit.key = (Name){u"System\\Example"};
    CHECK(!product_reg_add(&changes, &edit));
    edit.key = link.name;
    edit.type = 1;
    edit.data[1] = 0xd8;
    CHECK(!product_reg_add(&changes, &edit));
    edit.data[1] = 0;
    edit.data[2] = 'X';
    CHECK(!product_reg_add(&changes, &edit));
    memset(assigned_package, 0, sizeof assigned_package);
    registry = prior;
}

static void product_registration(Message batch) {
    static const ProductRecord sample = {.fields = {{u"{F5AA3150-AD74-4F34-83A6-BAF66C993381}"},
                                                    {u"{8A916B97-B85F-41EE-8B8F-62EB4EB4D9BB}"},
                                                    {u"{4E930039-E045-4075-8404-F8B414FBC659}"},
                                                    {u"255.255.65535.1"},
                                                    {u"1041"},
                                                    {u"製品"},
                                                    {u"発行元"}}};
    u32 version;
    CHECK(product_number(sample.fields + ProductVersion, 1, &version) && version == ~0u);
    CHECK(!product_number(&(Name){u"256.0.1"}, 1, &version));
    CHECK(!product_number(&(Name){u"2.0.65536"}, 1, &version));
    CHECK(!product_number(&(Name){u"2..4"}, 1, &version));
    CHECK(!product_number(&(Name){u"1.1.1.1.1"}, 1, &version));
    CHECK(!product_number(&(Name){u"1.1"}, 0, &version));
    Message query = {.op = QueryProduct};
    product_request(&query);
    CHECK(query.value == 1605 && !query.n);
    query.n = 1;
    product_request(&query);
    CHECK(query.value == 87 && !query.n);
    unsigned meta = batch.service_bytes;
    u8 service[FileBytes];
    batch.n -= meta;
    memcpy(service, batch.data + batch.n, meta);
    append(&batch, 0, u"Installer", 0);
    unsigned index = batch.n;
    append(&batch, 0, u"Installer\\Local.msi", 4096);
    encode(batch.data + index, 2, DeployArchive);
    batch.value += 4096;
    memcpy(batch.data + batch.n, service, meta);
    batch.n += meta;
    u8 *dst = batch.data + batch.n;
    batch.n += ProductBytes;
    batch.service_bytes += ProductBytes;
    product_encode(dst, &sample);
    CHECK(deploy_volume(&batch) == 13); // medium length is not set
    media_length = 4096;
    unsigned cache = 0;
    CHECK(!validate_volume(&batch, &cache) && cache == media_length);
    CHECK(archive_request(&batch) == 5 && !prepared.a); // no actual medium
    product_registry(batch, &sample);
    // Key paths are validated by the broker, independently of the
    // worker's component selection. Neither the request nor a profile
    // query can install a component or point to the cache itself.
    ProductLink link = {.kind = LinkFile, .name = {u"Docs\\Big"}};
    CHECK(product_code(sample.fields + ProductId, link.code));
    ProductLink feature = {.kind = LinkLocal, .name = {u"First"}};
    ProductLinks links = {0}, copy;
    CHECK(product_link_add(&links, &link) && product_link_add(&links, &feature));
    // Features and components have independent indices. A forward
    // parent survives a round trip. Dangling edges and cycles do not.
    {
        ProductLinks nested = {0};
        ProductLink child = {.kind = LinkAbsent, .name = {u"Extra"}, .parent = 2};
        CHECK(product_link_add(&nested, &child) && product_link_add(&nested, &link));
        unsigned root = LinkHeader + nested.n;
        CHECK(product_link_add(&nested, &feature));
        u8 encoded[LinkHeader + LinkLimit];
        product_link_encode(encoded, &nested);
        unsigned size = product_link_size(&nested), at = 0;
        ProductLink read;
        CHECK(product_link_decode(&copy, encoded, size) && product_link_read(&copy, &at, &read) &&
              read.parent == 2 && read.kind == LinkAbsent);
        encoded[root] |= 8;
        CHECK(!product_link_decode(&copy, encoded, size));
        encoded[root] = LinkLocal;
        encoded[LinkHeader] = LinkAbsent | (3 << 3);
        CHECK(!product_link_decode(&copy, encoded, size));
        encoded[LinkHeader] = LinkAbsent | 8;
        CHECK(!product_link_decode(&copy, encoded, size));
        encoded[LinkHeader] = LinkAbsent | (2 << 3);
        encoded[LinkHeader + at] |= 8;
        CHECK(!product_link_decode(&copy, encoded, size));
        child.parent = LinkFeatures + 1;
        CHECK(!product_link_add(&nested, &child));
    }
    Message linked = batch;
    u8 *details = linked.data + linked.n;
    product_link_encode(details, &links);
    linked.n += product_link_size(&links);
    linked.service_bytes += product_link_size(&links);
    CHECK(!deploy_volume(&linked));
    {
        // Identical files and product. The application manifest cannot
        // carry a service record, launch arguments or service permissions.
        Message app = linked;
        unsigned at = app.n - app.service_bytes;
        u8 *tag = app.data + at;
        memmove(tag + 8, tag + meta, app.service_bytes - meta);
        app.n -= meta - 8;
        app.service_bytes -= meta - 8;
        encode(tag, 8, AppManifest);
        CHECK(deploy_volume(&app) == 123);
        install_service = 0;
        install_application = 1;
        CHECK(deploy_volume(&app) == 5);
        memcpy(assigned_package, sample.fields[ProductPackage].ch, sizeof assigned_package);
        CHECK(deploy_volume(&linked) == 5);
        CHECK(!deploy_volume(&app));
        assigned_package[1] ^= 1;
        CHECK(deploy_volume(&app) == 1625);
        assigned_package[1] ^= 1;
        for (unsigned i = 0; i < 8; i++) {
            tag[i] ^= 1;
            CHECK(deploy_volume(&app) == 5);
            tag[i] ^= 1;
        }
        encode(tag + 6, 2, ScStartArgs | ScRights | ScImageArgs);
        CHECK(deploy_volume(&app) == 5);
        encode(tag, 8, AppManifest);
        app.n = at + 8;
        app.service_bytes = 8;
        CHECK(deploy_volume(&app) == 123);
        memset(assigned_package, 0, sizeof assigned_package);
        install_application = 0;
        install_service = 1;
        CHECK(!saved_service.bound && !saved_product.fields[ProductId].ch[0]);
    }
    CHECK(!saved_product.links.n && !saved_product.fields[0].ch[0]);
    CHECK(product_link_decode(&copy, details, product_link_size(&links)));
    for (unsigned i = 0; i < product_link_size(&links); i++)
        CHECK(!product_link_decode(&copy, details, i));
    details[0] ^= 1;
    CHECK(deploy_volume(&linked) == 13);
    details[0] ^= 1;
    details[LinkHeader] = LinkFolder;
    CHECK(deploy_volume(&linked) == 13); // file is not a directory
    details[LinkHeader] = LinkFile;
    details[LinkHeader + 18] = 'x';
    CHECK(deploy_volume(&linked) == 13); // missing in this transaction
    details[LinkHeader + 18] = 'D';
    details[LinkHeader + 1] = 255;
    CHECK(deploy_volume(&linked) == 13);
    ProductLinks duplicates = links;
    CHECK(product_link_add(&duplicates, &link));
    product_link_encode(details, &duplicates);
    CHECK(!product_link_decode(&copy, details, product_link_size(&duplicates)));
    duplicates = links;
    feature.kind = LinkAbsent;
    CHECK(product_link_add(&duplicates, &feature));
    product_link_encode(details, &duplicates);
    CHECK(!product_link_decode(&copy, details, product_link_size(&duplicates)));
    link.name = product_cache;
    links.n = 0;
    CHECK(product_link_add(&links, &link));
    product_link_encode(details, &links);
    CHECK(!product_link_decode(&copy, details, product_link_size(&links)));
    link.name = (Name){u"..\\Secret"};
    links.n = 0;
    CHECK(product_link_add(&links, &link));
    product_link_encode(details, &links);
    CHECK(!product_link_decode(&copy, details, product_link_size(&links)));
    query.a = 2;
    product_request(&query);
    CHECK(query.value == 87 && !query.n);
    // A cache must be the last archive extent, not just any file of
    // the right name and size. Insert data after it in a forged manifest.
    Message extra = batch;
    extra.n -= extra.service_bytes;
    unsigned after = extra.n;
    append(&extra, 0, u"Trailing", 1);
    encode(extra.data + after, 2, DeployArchive);
    memcpy(extra.data + extra.n, batch.data + batch.n - batch.service_bytes, batch.service_bytes);
    extra.n += extra.service_bytes;
    extra.value++;
    CHECK(deploy_volume(&extra) == 13);
    // Check large layouts without allocating them or using a real fd.
    unsigned capacity = archive_capacity;
    archive_capacity = archive_option("512");
    for (unsigned i = 0; i < 3; i++) {
        unsigned size = i == 0 ? 171610112 : i == 1 ? 178188288 : ProductCacheLimit;
        media_length = size;
        extra = batch;
        extra.value += size - 4096;
        encode(extra.data + index + 4, 4, size);
        cache = 0;
        CHECK(!validate_volume(&extra, &cache) && cache == size);
        media_length += 512;
        CHECK(deploy_volume(&extra) == 13);
        if (i == 2) {
            encode(extra.data + index + 4, 4, media_length);
            extra.value += 512;
            CHECK(deploy_volume(&extra) == 13);
        }
    }
    archive_capacity = capacity;
    media_length = 4096;
    CHECK(!deploy_volume(&batch));
    CHECK(!saved_product.fields[ProductId].ch[0]);
    dst[0] = '0';
    CHECK(deploy_volume(&batch) == 13);
    product_encode(dst, &sample);
    dst[ProductBytes - 1] = 1;
    CHECK(deploy_volume(&batch) == 13);
    product_encode(dst, &sample);
    dst[2 * NameUnits * ProductVersion] = '9';
    CHECK(deploy_volume(&batch) == 13);
    product_encode(dst, &sample);
    batch.service_bytes--;
    batch.n--;
    CHECK(deploy_volume(&batch) == 123);
    batch.service_bytes++;
    batch.n++;
    batch.data[index + 8] = 'Z';
    CHECK(deploy_volume(&batch) == 3);
    media_length = 0;
    unchanged();
}

#include "msiargs/unit.h"
#include "msicommand/unit.h"
static void service_registration(Message good) {
    unsigned start = good.n;
    u8 *p = good.data + start;
    const u16 key[] = u"Task", display[] = u"私有", path[] = u"Docs\\Big";
    encode(p, 2, sizeof(key) - 2);
    encode(p + 2, 2, sizeof(display) - 2);
    encode(p + 4, 2, sizeof(path) - 2);
    encode(p + 6, 2, 2);
    memcpy(p + 8, key, sizeof(key) - 2);
    memcpy(p + 8 + sizeof(key) - 2, display, sizeof(display) - 2);
    unsigned pos = 8 + sizeof(key) - 2 + sizeof(display) - 2;
    memcpy(p + pos, path, sizeof(path) - 2);
    good.service_bytes = pos + sizeof(path) - 2;
    good.n += good.service_bytes;
    CHECK(deploy_volume(&good) == 5);
    install_service = 1;
    CHECK(deploy_volume(&good) == 5);
    state_scope[0] = 's';
    media_path = "test";
    CHECK(!deploy_volume(&good));
    CHECK(!saved_service.name.ch[0]);
    product_registration(good);
    start_installed = 1;
    CHECK(job_worker(2) && !job_worker(0) && !job_worker(1));
    CHECK(deploy_volume(&good) == 193);
    static const u8 reference[45000];
    approved[2] =
        (Approval){.name = {u"Docs\\Big"}, .bytes = sizeof reference, .reference = reference};
    approved_library_count[2] = 1;
    CHECK(deploy_volume(&good) == 193);
    approved_library_count[2] = 0;
    approved[2].bytes--;
    CHECK(deploy_volume(&good) == 193);
    approved[2].bytes++;
    CHECK(!deploy_volume(&good) && install_candidate.length == sizeof reference);
    service_image_args(good);
    service_control_args(good);
    CHECK(!saved_service.name.ch[0] && !installing.installed && !find_disk(&approved[2].name));
    CHECK(install_image() == 193); // no complete staged archive
    CHECK(!install_request_allowed(ScRegister));
    job_phase = JobStarting;
    CHECK(!install_request_allowed(ScReport));
    Message read = {.op = ReadImage, .a = 1, .n = sizeof reference};
    install_read(&read);
    CHECK(read.error == 5 && !approved[2].consumed && !read.n);
    read = (Message){.op = ReadImage, .n = 1};
    install_read(&read);
    CHECK(read.error == 5 && !approved[2].consumed && !read.n);
    approved[2].consumed = 1;
    CHECK(install_request_allowed(ScReport) && install_request_allowed(WaitBatch));
    CHECK(!install_request_allowed(ScManager) && !install_request_allowed(OpenDisk) &&
          !install_request_allowed(CommitArchive) && !install_request_allowed(NetworkComplete) &&
          !install_request_allowed(OpenKey) && !install_request_allowed(NetSocket));
    read = (Message){.op = ReadImage, .n = sizeof reference};
    install_read(&read);
    CHECK(read.error == 5 && !read.n);
    approved[2] = (Approval){0};
    installing = (ScManagerState){0};
    install_candidate = (MemoryFile){0};
    job_phase = JobReady;
    start_installed = 0;
    boot_network = 1;
    CHECK(job_worker(2) && !job_worker(1) && !job_worker(0));
    CHECK(boot_archive(2, approved + 2) && !boot_archive(2, approved + 1));
    CHECK(!boot_archive(1, approved + 1) && !install_request_allowed(ReadImage));
    job_phase = JobStarting;
    CHECK(install_request_allowed(ReadImage) && !install_request_allowed(ScReport));
    approved[2].consumed = 1;
    job_phase = JobRunning;
    CHECK(install_request_allowed(ScReport) && !install_request_allowed(ReadImage));
    CHECK(!install_request_allowed(ReadPackage) && !install_request_allowed(CacheArchive) &&
          !install_request_allowed(PrepareArchive) && !install_request_allowed(OpenDisk) &&
          !install_request_allowed(ScCreate) && !install_request_allowed(NetSocket));
    approved[2].consumed = 0;
    job_phase = JobReady;
    boot_network = 0;
    // The broker cannot accept a service pointing outside this batch,
    // an invalid service name, a reserved name or a partial record.
    p[pos + 10] = 'Q';
    CHECK(deploy_volume(&good) == 2);
    p[pos + 10] = 'B';
    p[8] = '/';
    CHECK(deploy_volume(&good) == 123);
    p[8] = 'T';
    p[6] = 1;
    CHECK(deploy_volume(&good) == 123);
    p[6] = 2;
    saved_service.name.ch[0] = 'X';
    CHECK(deploy_volume(&good) == 1073);
    saved_service.name.ch[0] = 0;
    __typeof__(service_group) prior = service_group;
    configure_group("Task");
    CHECK(deploy_volume(&good) == 1073);
    service_group = prior;
    good.n--;
    CHECK(deploy_volume(&good) != 0);
    good.service_bytes = good.n + 1;
    CHECK(deploy_volume(&good) == 5);
    good.n = start;
    good.service_bytes = 0;
    CHECK(deploy_volume(&good) == 5);
    CHECK(!saved_service.name.ch[0]);
    media_path = 0;
    state_scope[0] = 0;
    install_service = 0;
    unchanged();
}
static void check_slot_crc(void) {
    // Independent bitwise definition, including fragments on either side
    // of (or inside) the checksum field. Exercise cold and warm tables.
    u8 data[2096];
    for (unsigned i = 0; i < sizeof data; ++i)
        data[i] = (u8)((i * 113u) ^ (i >> 4));
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (unsigned shift = 0; shift < 16; ++shift) {
            u8 *p = data + shift;
            unsigned sizes[] = {0,  1,  20, 21,   22,   23,   24,          25,
                                39, 40, 41, 1047, 1048, 1049, 2048 + shift};
            for (unsigned j = 0; j < sizeof sizes / sizeof sizes[0]; ++j) {
                unsigned n = sizes[j];
                u32 ref = ~0u;
                for (unsigned i = 0; i < n; ++i) {
                    if (i < 20 || i >= 24)
                        ref ^= p[i];
                    for (unsigned bit = 0; bit < 8; ++bit)
                        ref = (ref >> 1) ^ (ref & 1 ? 0xedb88320u : 0);
                }
                CHECK(state_crc(p, n) == ~ref);
                for (unsigned k = 0; k <= n && k <= 40; ++k) {
                    u32 crc = state_crc_part(~0u, p, k, 0);
                    CHECK(state_crc_part(crc, p + k, n - k, k) == ref);
                }
            }
        }
    }
}
// The on-disk CRC must agree with the bitwise definition regardless
// of the slot alignment, page index or both halves of the serial.
static void check_archive_crc(void) {
    u8 bytes[ArchivePage + 16];
    u64 old = volume_serial;
    for (unsigned start = 0; start < 16; ++start) {
        unsigned page = 8191 - start * 113;
        volume_serial = 0x96c0a17b2854e32ful + 0x10a001234ul * start;
        u8 *data = bytes + start;
        u32 expected = ~(page ^ (u32)volume_serial ^ (u32)(volume_serial >> 32));
        for (unsigned i = 0; i < ArchivePage; ++i) {
            data[i] = (u8)((i * 17u) ^ (i >> 6) ^ start);
            expected ^= data[i];
            for (unsigned j = 0; j < 8; ++j)
                expected = (expected >> 1) ^ (expected & 1 ? 0xedb88320u : 0);
        }
        CHECK(archive_crc(page, data) == ~expected);
        data[ArchivePage - 1] ^= 1;
        CHECK(archive_crc(page, data) != ~expected);
    }
    volume_serial = old;
}
static void media_sequence(void) {
    unsigned c = ArchiveChunk, total = 4 * c, room = 8 * c;
    unsigned window = 8 * 1024 * 1024;
    CHECK(media_window(c + 1, total) == c - 1);
    CHECK(media_window(c + 1, c + 17) == 16);
    CHECK(media_window(c, 2 * c - 1) == c - 1);
    CHECK(media_window(c, 3 * c + 17) == 2 * c);
    CHECK(media_window(c, 2 * window) == window - c);
    CHECK(media_window(window, 3 * window + 17) == window);
    CHECK(media_window(window - c, window + c) == c);
    CHECK(!media_window(total, total) && !media_window(total + 1, total));
    MediaBatch initial = {0}, first = {0x100000007ul, c, 29};
    MediaBatch second = {first.serial, 2 * c, c + 29};
    CHECK(media_batch_valid(&first, &initial, total, room));
    CHECK(media_batch_valid(&second, &first, total, room));
    CHECK(!media_batch_valid(&second, &initial, total, room)); // skipped packet
    CHECK(!media_batch_valid(&first, &first, total, room));   // replay
    CHECK(!media_batch_valid(&second, &first, 2 * c + 28, room));
    CHECK(!media_batch_valid(&first, &initial, total, 4 * c));
    CHECK(!media_batch_valid(&second, &first, total, 3 * c));
    MediaBatch bad = second;
    ++bad.serial;
    CHECK(!media_batch_valid(&bad, &first, total, room));
    bad = second;
    ++bad.offset;
    CHECK(!media_batch_valid(&bad, &first, total, room));
    bad = second;
    ++bad.source;
    CHECK(!media_batch_valid(&bad, &first, total, room));
    bad.source = ~0u;
    CHECK(!media_batch_valid(&bad, &first, total, room));
    bad = (MediaBatch){first.serial, 2 * c, 0};
    CHECK(media_batch_valid(&bad, &initial, total, room)); // aligned cache
    bad.serial = 0;
    CHECK(!media_batch_valid(&bad, &initial, total, room));
}
static void archive_transactions(void) {
    media_sequence();
    check_slot_crc();
    check_archive_crc();
    CHECK(archive_option("4") == 4 * 1024 * 1024 && archive_option("256") == 256 * 1024 * 1024);
    CHECK(archive_option("512") == 512u * 1024 * 1024);
    CHECK(!archive_option("513") && !archive_option("511"));
    CHECK(archive_cache_step(37, ArchiveChunk + 1) == ArchiveChunk - 37);
    CHECK(archive_cache_step(ArchiveChunk, ArchiveChunk + 1) == 1);
    CHECK(archive_cache_step(0, 5 * ArchiveChunk) == 4 * ArchiveChunk);
    CHECK(archive_cache_step(ArchiveChunk, 6 * ArchiveChunk) == 3 * ArchiveChunk);
    CHECK(archive_cache_step(4 * ArchiveChunk, 6 * ArchiveChunk + 13) == 2 * ArchiveChunk);
    CHECK(archive_cache_step(6 * ArchiveChunk, 6 * ArchiveChunk + 13) == 13);
    CHECK(archive_cache_step(4 * ArchiveChunk - 5, 8 * ArchiveChunk) == 5);
    CHECK(!archive_cache_step(10, 10) && !archive_cache_step(11, 10));
    CHECK(!archive_option("1024") && !archive_option("08") && !archive_option("4x"));
    CHECK(archive_deadline(20, 50) == 50 && archive_deadline(20, 9000000020ul) == 5000000020ul);
    u8 archive_scratch[ArchiveRow];
    u32 crc = ~0u;
    for (unsigned i = 0; i < ArchivePage; i++) {
        archive_scratch[i] = (u8)(13 * i);
        crc ^= archive_scratch[i];
        for (unsigned j = 0; j < 8; j++)
            crc = (crc >> 1) ^ (crc & 1 ? 0xedb88320u : 0);
    }
    CHECK(archive_crc(0, archive_scratch) == ~crc);
    CHECK(archive_crc(1, archive_scratch) != ~crc);
    volume_serial = 3;
    CHECK(archive_crc(0, archive_scratch) != ~crc);
    volume_serial = 0;
    Message request = {.op = PrepareArchive, .a = 52, .value = 45000};
    append(&request, 0, u"Docs", 0);
    unsigned start = request.n;
    append(&request, 0, u"Docs\\Big", 45000);
    encode(request.data + start, 2, DeployArchive);
    CHECK(deploy_volume(&request) == 112);
    archive_capacity = archive_option("4");
    // Fake descriptor number only. No complete page or commit is submitted.
    state_fd = 90;
    service_registration(request);
    Message extended = request;
    extended.n = FileBytes + 1;
    extended.service_bytes = FileBytes;
    install_service = 1;
    int pipe = channels[1].request[0];
    CHECK(separate_manifest(&extended) && accept_manifest(pipe, &extended));
    CHECK(!accept_manifest(pipe + 1, &extended));
    extended.a--;
    CHECK(!accept_manifest(pipe, &extended));
    extended.a++;
    prepared.a = 52;
    CHECK(!accept_manifest(pipe, &extended));
    prepared.a = 0;
    extended.c = 1;
    CHECK(!accept_manifest(pipe, &extended));
    extended.service_bytes = extended.n;
    CHECK(!separate_manifest(&extended) && deploy_volume(&extended) == 87);
    extended.service_bytes = ServiceManifestBytes;
    extended.n = ServiceManifestBytes + FileBytes;
    CHECK(separate_manifest(&extended));
    extended.n++;
    CHECK(!separate_manifest(&extended));
    extended.service_bytes++;
    CHECK(!separate_manifest(&extended) && deploy_volume(&extended) == 87);
    extended.n--;
    extended.service_bytes--;
    extended.op = DeployFiles;
    CHECK(!separate_manifest(&extended) && deploy_volume(&extended) == 87);
    install_service = 0;
    CHECK(!service_read_allowed(0, 52) && !service_read_allowed(1, 51));
    CHECK(service_read_allowed(1, 52));
    Message m = request;
    m.op = DeployFiles;
    CHECK(deploy_volume(&m) == 87);
    m = request;
    m.value = 100;
    CHECK(deploy_volume(&m) == 87);
    m = request;
    m.c = 1;
    CHECK(archive_request(&m) == 5);
    m = request;
    deploy_request(0, &m);
    CHECK(m.value == 5 && !prepared.a);
    scm.deadline = 5000000000ul;
    m = request;
    deploy_request(1, &m);
    CHECK(!m.value && prepared.a == 52 && !net_host.installed);
    CHECK(archive_limit == 30000000000ul && archive_request(&request) == 87);
    m = (Message){.op = CacheArchive, .a = 52};
    CHECK(archive_request(&m) == 87 && !staged && !stage_cost);
    // Deliberately no I/O. A missing or replayed request, a worker
    // payload for cache bytes, and a premature commit must all fail.
    staged_cache = media_length = 4096;
    media_fd = 91;
    CHECK(next_archive_size() == 45000 - 4096);
    CHECK(archive_request(&m) == 87);
    staged = 45000 - 4096;
    CHECK(!next_archive_size());
    CHECK(archive_request(&m) == 87);
    m.b = staged;
    m.n = 1;
    CHECK(archive_request(&m) == 87);
    m.n = 0;
    m.value = 1;
    CHECK(archive_request(&m) == 87);
    CHECK(archive_request(&(Message){.op = CommitArchive, .a = 52}) == 87);
    CHECK(archive_request(&(Message){.op = StageArchive, .a = 52, .n = 4096, .b = staged}) == 87);
    staged = staged_cache = media_length = 0;
    media_fd = -1;
    m = batch();
    deploy_request(1, &m);
    CHECK(m.value == 87);
    m = (Message){.op = CommitArchive, .a = 52};
    CHECK(archive_request(&m) == 87);
    channels[1].request[0] = 72;
    m = (Message){.op = StageArchive, .a = 52, .n = 45000};
    CHECK(!archive_packet(73, &m) && archive_packet(72, &m));
    m.a = 51;
    CHECK(!archive_packet(72, &m) && archive_request(&m) == 5);
    m.a = 52;
    m.b = 1;
    CHECK(!archive_packet(72, &m) && archive_request(&m) == 87);
    m.b = 0;
    m.n--;
    CHECK(!archive_packet(72, &m) && archive_request(&m) == 87);
    m.n++;
    stage_cost = archive_capacity - 1;
    CHECK(!archive_packet(72, &m) && archive_request(&m) == 1816);
    stage_cost = 0;
    prepared.value = ArchiveChunk + 13;
    m.n = ArchivePage;
    CHECK(!archive_packet(72, &m));
    m.n = ArchiveChunk;
    CHECK(archive_packet(72, &m));
    {
        u8 *original = archive_pending;
        unsigned saved_rows = archive_rows;
        archive_rows = ArchiveBurst;
        submission = reserve(SubmitSize);
        m.n = 2 * ArchivePage;
        CHECK(!archive_packet(72, &m));
        m.n = ArchiveChunk;
        CHECK(archive_packet(72, &m));
        archive_pending = reserve(CacheFrame);
        submission_size = SubmitSize;
        memset(submission, 0x75, SubmitSize);
        CHECK(!archive_wire(Read, 73, &m));
        --submission_size;
        CHECK(!archive_wire(Read, 72, &m));
        ++submission_size;
        CHECK(archive_wire(Read, 72, &m));
        memset(submission, 0x9c, SubmitSize);
        for (unsigned j = 0; j < CacheFrame; ++j)
            CHECK(archive_pending[j] == (j >= CacheFrame - 4 ? 0 : 0x75));
        // Reuse the frame for exactly the thirteen remaining bytes.
        // Check the old cursor and the full-size replay before advancing.
        staged = ArchiveChunk;
        CHECK(!archive_wire(Read, 72, &m));
        m.b = staged;
        CHECK(!archive_wire(Read, 72, &m));
        m.n = 13;
        CHECK(archive_wire(Read, 72, &m));
        memset(submission, 0xb1, SubmitSize);
        for (unsigned j = 0; j < CacheFrame; ++j)
            CHECK(archive_pending[j] == (j < 13 ? 0x9c : j >= CacheFrame - 4 ? 0 : 0x75));
        archive_rows = saved_rows;
        staged = m.b = 0;
        m.n = ArchiveChunk;
        // A bystander cannot keep the input mapping even if the frame
        // is still pending in the parent.
        own_delivery(Clients);
        CHECK(!submission && !submission_size);
        CHECK(!call(UnmapHost, archive_pending, CacheFrame, 0));
        archive_pending = original;
    }
    m.n++;
    CHECK(!archive_packet(72, &m) && !archive_wire(Write, 72, &m));
    m.n = 13;
    staged = ArchiveChunk;
    CHECK(!archive_packet(72, &m));
    m.b = staged;
    CHECK(archive_packet(72, &m));
    clear_archive();
    CHECK(!archive_limit && !prepared.a && !archive_packet(72, &m) && archive_request(&m) == 5);
    CHECK(!archive_used && !net_host.installed);
    archive_capacity = 0;
    state_fd = -1;
    scm.deadline = 0;
    unchanged();
}
static void check_inspection_reader(void) {
    u8 data[] = {77, 90, 65, 66};
    Message get = {.op = ReadImage, .n = VolumeBytes};
    inspect_state = clients = file_count = 1;
    inspect_program_name = (Name){u"Test.exe"};
    inspect_program_limit = LargeExeLimit;
    files[0] = (MemoryFile){.name = inspect_program_name, .length = sizeof data, .bytes = data};
    for (unsigned op = 0; op <= LastRequest + 1; op++)
        CHECK(inspect_allowed(&(Message){.op = op}) == (op == ReadImage || op == Diagnostic));
    for (unsigned i = 0; i < 10; i++) {
        Message m = get;
        if (!i)
            m.a = 1;
        if (i == 1)
            m.b = 1;
        if (i == 2)
            m.n--;
        if (i == 3)
            m.op = ReadDisk;
        files[0].acl.size = i == 4 ? 8 : 0; // Empty DACL.
        files[0].pending = i == 5;
        files[0].directory = i == 6;
        inspect_program_limit = i == 7 ? sizeof data - 1 : LargeExeLimit;
        clients = i == 8 ? 2 : 1;
        inspect_read_program(i == 9, &m);
        CHECK(m.error && !m.n && !m.value && !inspect_cursor && !inspect_closed);
    }
    Message result = get;
    inspect_read_program(0, &result);
    CHECK(!result.error && result.n == sizeof data && result.value == sizeof data);
    CHECK(inspect_closed && inspect_cursor == sizeof data && decode(transfer_bytes, 4) == 0x42415a4d);
    for (unsigned op = 0; op <= LastRequest + 1; op++)
        CHECK(inspect_allowed(&(Message){.op = op}) == (op == Diagnostic));
    inspect_read_program(0, &get);
    CHECK(get.error && !get.n && !get.value && !files[0].image_owners && !approved[0].reference);
    files[0] = (MemoryFile){0};
    inspect_program_name = (Name){0};
    file_count = inspect_program_limit = inspect_cursor = inspect_closed = inspect_state = 0;
}
// The loader may request a frame only on its own channel after the
// approved service has been restored. Check both ends of a misaligned
// file and reject any cursor jump, including a replay after completion.
static void check_service_frames(void) {
    const unsigned bytes = FullExeLimit + 29;
    u8 *cache = reserve(bytes);
    u8 *page = reserve(ArchiveChunk);
    for (unsigned i = 0; i < bytes; i++)
        cache[i] = (u8)(i * 37 + (i >> 16));
    service_cache.data = cache;
    service_cache.filled = service_cache.bytes = bytes;
    service_cache.sealed = 1;
    approved[2] = (Approval){.name = {{'J'}}, .bytes = bytes, .reference = cache};
    install_candidate = (MemoryFile){.archive = 4, .length = bytes, .name = approved[2].name};
    clients = 5;
    start_installed = prepared.a = 1;
    job_phase = JobStarting;
    prepared.value = staged = archive_capacity = bytes + 3;
    delivery[2] = page;
    delivery_size[2] = ArchiveChunk;
    verifier.step = ReviewFinal;
    CHECK(valid_candidate() && captured_service());
    CHECK(install_request_allowed(ReadImageFrame) && !install_request_allowed(ReadImage));
    memset(page, 0x5e, ArchiveChunk);
    for (unsigned i = 0; i < 15; ++i) {
        unsigned owner = i == 0 ? Clients : i == 1 ? 1 : i == 2 ? 4 : 2;
        Message m = {.op = i == 3 ? ReadImage : ReadImageFrame,
                     .a = i == 4,
                     .b = i == 5,
                     .c = i == 6,
                     .n = i == 7,
                     .value = i == 8};
        delivery_size[2] = i == 9 ? VolumeBytes : ArchiveChunk;
        service_cache.sealed = i != 10;
        service_cache.borrowed = i == 11;
        verifier.failed = i == 12;
        verifier.step = i == 13 ? ReviewPrefix : ReviewFinal;
        job_phase = i == 14 ? JobReady : JobStarting;
        read_service_frame(owner, &m);
        CHECK(m.error == 5 && !m.n && !m.value && !m.c && !approved[2].cursor &&
              !approved[2].consumed);
    }
    for (unsigned i = 0; i < ArchiveChunk; ++i)
        CHECK(page[i] == 0x5e);
    job_phase = JobStarting;
    unsigned pos = 0;
    while (pos < bytes) {
        unsigned n = !pos                         ? ArchiveChunk - 3
                     : bytes - pos < ArchiveChunk ? bytes - pos
                                                  : ArchiveChunk;
        Message m = {.op = ReadImageFrame, .b = pos};
        read_service_frame(2, &m);
        CHECK(!m.error && m.value == bytes && !m.n && m.c == n);
        for (unsigned i = 0; i < n; ++i)
            CHECK(page[i] == cache[pos + i]);
        Message replay = {.op = ReadImageFrame, .b = pos};
        read_service_frame(2, &replay);
        pos += n;
        CHECK(replay.error == 5 && !replay.c && !replay.value && approved[2].cursor == pos);
        CHECK(approved[2].consumed == (pos == bytes));
    }
    CHECK(!call(UnmapHost, page, ArchiveChunk, 0));
    CHECK(!call(UnmapHost, cache, bytes, 0));
    delivery[2] = 0;
    delivery_size[2] = 0;
    approved[2] = (Approval){0};
    install_candidate = (MemoryFile){0};
    verifier.step = clients = start_installed = 0;
    job_phase = JobReady;
    prepared.a = prepared.value = staged = archive_capacity = 0;
    memset(&service_cache, 0, sizeof service_cache);
}
static void check_deferred_program(void) {
    CHECK(!program_permitted(ReadImage) && !program_permitted(ReadCodePage));
    CHECK(!program_permitted(ProcessFinished) && !program_permitted(Output));
    CHECK(!program_permitted(RunInstallProgram) && !program_permitted(StageArchive));
    CHECK(program_permitted(Diagnostic));
    clients = 4;
    deferred = (ProgramPermit){.slot = 3, .bytes = LargeExeLimit + 1, .file = {{'B'}}};
    CHECK(service_clients() == 3 && program_worker(3) && !program_worker(2));
    files[0] = (MemoryFile){.name = {{'B'}}, .length = deferred.bytes, .archive = 3};
    file_count = 1;
    CHECK(program_member(1, 0) == 193);
    CHECK(!program_member(0, 0));
    CHECK(program_member(0, 1) == 5);
    CHECK(!valid_program_source());
    program_phase = ProgramLoading;
    CHECK(program_permitted(ReadImage) && !program_permitted(ReadCodePage));
    CHECK(!program_permitted(ReadImageFrame));
    u8 stamp[32];
    memset(stamp, 0x5e, sizeof stamp);
    // Supply a valid private plan without a live verifier. Every invalid
    // request must fail at the broker, before attempting any verification.
    system_services = 1;
    net_host.phase = NetServing;
    net_host.number = prepared.a = 52;
    net_host.active = InstallerPort + 1;
    net_host.claimed = 1;
    service_group.entries[InstallerPort].status[1] = ServiceRunning;
    assigned_package[0] = 'P';
    channels[3].pid = 1;
    prepared.value = staged = archive_capacity = deferred.bytes + 2;
    code_copy = stamp;
    CHECK(valid_program_source());
    service_cache.data = stamp;
    service_cache.sealed = service_cache.borrowed = 1;
    delivery[3] = stamp;
    delivery_size[3] = ArchiveChunk;
    CHECK(!program_permitted(ReadImage) && program_permitted(ReadImageFrame));
    CHECK(!program_permitted(CommitArchive) && !program_permitted(ProcessFinished));
    for (unsigned i = 0; i < 12; ++i) {
        Message m = {.op = i == 11 ? ReadImage : ReadImageFrame};
        unsigned owner = i == 0 ? 1 : i == 1 ? Clients : 3;
        m.a = i == 2;
        m.b = i == 3;
        m.c = i == 4;
        m.n = i == 5;
        m.value = i == 6;
        service_cache.borrowed = i != 7;
        service_cache.sealed = i != 8;
        delivery_size[3] = i == 9 ? VolumeBytes : ArchiveChunk;
        delivery[3] = i == 10 ? 0 : stamp;
        read_program_frame(owner, &m);
        CHECK(m.error == 5 && !m.n && !m.c && !m.value && !program_cursor && !verifier.pos);
        CHECK(program_phase == ProgramLoading);
    }
    // A valid request cannot publish a frame when review is unavailable.
    Message valid = {.op = ReadImageFrame};
    read_program_frame(3, &valid);
    CHECK(valid.error == 193 && !valid.value && !valid.c && !program_cursor && !verifier.pos);
    CHECK(program_phase == ProgramRejected && !program_permitted(ReadImageFrame));
    for (unsigned i = 0; i < sizeof stamp; ++i)
        CHECK(stamp[i] == 0x5e);
    code_copy = 0;
    assigned_package[0] = channels[3].pid = 0;
    prepared.value = staged = archive_capacity = 0;
    net_host.number = prepared.a = net_host.active = net_host.claimed = 0;
    service_group.entries[InstallerPort].status[1] = 0;
    net_host.phase = system_services = 0;
    delivery[3] = 0;
    delivery_size[3] = 0;
    service_cache.data = 0;
    service_cache.borrowed = service_cache.sealed = 0;
    program_phase = ProgramRunning;
    CHECK(!program_permitted(ReadImage) && program_permitted(ReadCodePage));
    CHECK(!program_permitted(ReadImageFrame));
    CHECK(program_permitted(ProcessFinished) && program_permitted(Output));
    CHECK(!program_permitted(RunInstallProgram) && !program_permitted(CommitArchive));
    CHECK(!program_permitted(StageArchive) && !program_permitted(PrepareArchive));
    program_phase = ProgramReported;
    CHECK(!program_permitted(ReadCodePage) && !program_permitted(ProcessFinished));
    CHECK(program_member(0, 1) == 5);
    program_phase = ProgramComplete;
    CHECK(!program_member(0, 1));
    files[0].archive++;
    CHECK(program_member(0, 1) == 5);
    files[0].length--;
    CHECK(program_member(0, 1) == 193);
    program_phase = ProgramIdle;
    deferred = (ProgramPermit){0};
    program_candidate = files[0] = (MemoryFile){0};
    file_count = clients = 0;
}
static void check_image_review(void) {
    CHECK(!checked_range(0, 1, 1) && !checked_range(1, 0, 1));
    CHECK(!checked_range(~0u, 2, ~0u) && checked_range(2, 5, 6));
    CHECK(!review_packet(0, 4, 0) && !review_packet(1, 4, 4));
    CHECK(review_packet(2, ArchiveChunk, 0) == ArchiveChunk - 1);
    CHECK(review_packet(2, ArchiveChunk, ArchiveChunk - 1) == 1);
    CHECK(review_pages(2, ArchivePage) == 2 && review_pages(1, ArchivePage) == 1);
    for (unsigned shift = 1; shift < ArchivePage; shift += 8179) {
        unsigned count = 0, size = 7 * ArchivePage + 21;
        for (unsigned pos = 0; pos < size;) {
            unsigned n = review_packet(shift, size, pos);
            CHECK(n && n <= ArchiveChunk && n <= size - pos);
            count += review_pages(shift + pos, n);
            pos += n;
        }
        CHECK(count == review_pages(shift, size));
    }
    u8 buf[32] = {0}, row[32] = {0};
    row[31] = 3;
    CHECK(!same_digest(buf, row));
    service_cache.bytes = LargeExeLimit;
    service_cache.data = buf;
    CHECK(!capture_service(1, row, 1) && !capture_service(0, row, 0));
    CHECK(capture_service(0, row, sizeof row) && same_digest(buf, row));
    CHECK(!capture_service(0, row, 1) && !capture_service(33, row, 1));
    CHECK(!captured_service() && !lend_code_window() && !review_restore() && !review_final());
    CHECK(cache_read(&install_candidate, 0, buf, 1) == 193);
    CHECK(!review_program(0, buf, 1) && !review_call(ReviewProgram, 0));
    service_cache.sealed = 1;
    CHECK(!capture_service(32, row, 1));
    memset(&service_cache, 0, sizeof service_cache);
}
static void protect_deployment(void) {
    // Never trust a staging worker to pick a pre-existing object.
    u8 packet[144] = {0};
    GuestSid world;
    CHECK(sid_known(1, 0, &world));
    unsigned length = sid_size(&world), total = 14 + 16 + length;
    u8 *acl = packet + 14;
    encode(packet, 4, total | (1u << 16));
    encode(packet + 4, 4, SecureDirectory | (2u << 16));
    encode(packet + 8, 2, 16 + length);
    encode(packet + 12, 2, 'D');
    encode(acl, 8, 2ul | ((16ul + length) << 16) | (1ul << 32));
    encode(acl + 8, 4, 0x0b00 | ((8 + length) << 16));
    encode(acl + 12, 4, 0x10000000); // OI CI IO GENERIC_ALL
    memcpy(acl + 16, world.data, length);
    file_count = 3;
    files[0] = (MemoryFile){.name = {{'D'}}, .directory = 1};
    files[1] = (MemoryFile){.name = {{'D','\\','C'}}, .directory = 1};
    files[2] = (MemoryFile){.name = {{'D','\\','C','\\','x'}}};
    ScRecord service = {0};
    unsigned used = 0;
    for (unsigned n = 0; n < total; ++n)
        CHECK(deploy_rights(&service, 0, packet, n, &used) == 13);
    CHECK(deploy_rights(&service, 1, packet, total, &used) == 5);
    packet[12] = '.';
    CHECK(deploy_rights(&service, 0, packet, total, &used) == 13);
    packet[12] = 'D';
    packet[4] = SecureFile;
    CHECK(deploy_rights(&service, 0, packet, total, &used) == 5);
    packet[4] = SecureDirectory;
    packet[5] = 8; // SACL control cannot be used on a file or directory.
    CHECK(deploy_rights(&service, 0, packet, total, &used) == 13);
    encode(packet + 4, 2, SecureDirectory | FileDaclAutoInherited);
    acl[10] = 0;
    CHECK(deploy_rights(&service, 0, packet, total, &used) == 1336);
    acl[10] = 8 + length;
    CHECK(!used && !files[0].acl.control);
    CHECK(!deploy_rights(&service, 0, packet, total, &used) && used == total);
    CHECK(!file_permits(files, FileReadControl) && !file_permits(files, FileWriteDac));
    CHECK(!parent_permits(&files[1].name, 1));
    CHECK(file_permits(files + 1, FileAll) && file_permits(files + 2, FileAll));
    const FileAcl *folder = &files[1].acl, *file = &files[2].acl;
    CHECK(folder->control == (FileDaclPresent | FileDaclAutoInherited | FileSystemOwner));
    CHECK(file->control == folder->control);
    Message view = {.a = 4};
    file_descriptor(files, &view);
    CHECK(decode(view.data + 2, 2) == 0x9404);
    file_descriptor(files + 1, &view);
    CHECK(decode(view.data + 2, 2) == 0x8404);
    file_descriptor(files + 2, &view);
    CHECK(decode(view.data + 2, 2) == 0x8404);
    CHECK(decode(folder->data + 4, 2) == 2 && decode(file->data + 4, 2) == 1);
    const u8 *first = folder->data + 8, *next = first + decode(first + 2, 2);
    CHECK(first[1] == 16 && decode(first + 4, 4) == FileAll);
    CHECK(next[1] == 27 && decode(next + 4, 4) == 0x10000000);
    CHECK(file->data[9] == 16 && decode(file->data + 12, 4) == FileAll);
    CHECK(deploy_rights(&service, 0, packet, total, &used) == 5);
    files[0].acl = (FileAcl){0};
    memcpy(packet + total, packet + 4, total - 4);
    encode(packet, 4, 2 * total - 4 + (2u << 16));
    CHECK(deploy_rights(&service, 0, packet, 2 * total - 4, &used) == 5);
    // A failed packet is discarded by the transaction.
    file_count = 0;
}
static void wide_directory(void) {
    CHECK(!file_count && entry_limit() == FileCount);
    archive_capacity = archive_option("4");
    CHECK(entry_limit() == PackageEntries);
    file_count = PackageEntries;
    for (unsigned i = 0; i < file_count; ++i) {
        MemoryFile *f = files + i;
        *f = (MemoryFile){.identity = 10 + i};
        for (unsigned j = 0; j < NameUnits - 1; ++j)
            f->name.ch[j] = 'a' + i;
        if (i < FileCount)
            f->acl.size = FileAclBytes;
    }
    CHECK(acl_room(0, 0) && !acl_room(0, 1) && acl_room(files, FileAclBytes));
    CHECK(!acl_room(files + FileCount, 1));
    FileCursor cursor = {0};
    handles[0][0] = (Handle){.file = &volume_root_file, .rights = 1, .cursor = &cursor};
    opens[0] = 1;
    unsigned seen = 0;
    for (unsigned pass = 0; pass < 3; ++pass) {
        Message m = {.a = 37, .c = ~0u, .value = handle_number(0, 0), .io_context = ~0ul};
        u32 status = enumerate_directory(0, &m, 0);
        CHECK(m.n <= FileBytes && m.io_context == ~0ul);
        if (pass == 2) {
            CHECK(status == ScanEnd && !m.n);
            break;
        }
        CHECK(!status && m.n);
        for (unsigned i = 0;;) {
            CHECK(i + 104 <= m.n);
            if (seen >= 2)
                CHECK(decode(m.data + i + 96, 8) == 10 + seen - 2);
            ++seen;
            unsigned next = decode(m.data + i, 4);
            if (!next)
                break;
            CHECK(!(next & 7) && next >= 104 && next < m.n - i);
            i += next;
        }
    }
    CHECK(seen == PackageEntries + 2);
    Message list = {0};
    Name star = {u"*"};
    CHECK(!scan_directory(&list, &star) && list.n <= FileBytes);
    handles[0][0] = (Handle){0};
    memset(files, 0, sizeof(files));
    opens[0] = file_count = archive_capacity = 0;
}
static void panel_record(void) {
    const Name icon = {u"Installer\\Example.ico"};
    ProductRecord raw = {.panel = ArpVisible | ArpNoModify, .icon = icon}, r = {0};
    MemoryFile cache = {.archive = 2050};
    u8 bytes[ArpRecordBytes];
    panel_encode(bytes, &raw);
    file_count = 1;
    files[0] = (MemoryFile){.name = icon, .archive = 2, .length = 70};
    CHECK(panel_decode(&r, bytes, &cache, 0, 100));
    CHECK(r.installed == 100 && r.kilobytes == 3 && r.panel == raw.panel && same_name(&r.icon, &icon));
    CHECK(!panel_decode(&r, bytes, &cache, 1, 100));
    CHECK(!panel_decode(&r, bytes, &cache, 0, 0));
    CHECK(!panel_decode(&r, bytes, &cache, 0, ~0ul));
    files[0].length = cache.archive;
    CHECK(!panel_decode(&r, bytes, &cache, 0, 100));
    files[0].length = 70;
    bytes[sizeof(bytes) - 1] = 1;
    CHECK(!panel_decode(&r, bytes, &cache, 0, 100));
    bytes[sizeof(bytes) - 1] = 0;
    bytes[0] = ArpNoModify;
    CHECK(!panel_decode(&r, bytes, &cache, 0, 100));
    bytes[0] = 0x81;
    CHECK(!panel_decode(&r, bytes, &cache, 0, 100));
    raw.icon = (Name){u"Installer\\Example.exe"};
    panel_encode(bytes, &raw);
    files[0].name = raw.icon;
    CHECK(!panel_decode(&r, bytes, &cache, 0, 100));
    files[0] = (MemoryFile){0};
    file_count = 0;
}
// Offline comparison of our stress fixture. No execution, publishing
// or guest read credit. The source is stdin. The state opens read-only.
static _Noreturn void cache_fixture(const char *option, const char *path) {
    const char flag[] = "--cache-image";
    for (unsigned i = 0; i < sizeof flag; ++i)
        CHECK(option[i] == flag[i]);
    CHECK(set_state_scope("demo/coupled"));
    archive_capacity = 256 * 1024 * 1024;
    inspect_state = 1;
    registry = (Registry *)reserve(sizeof *registry);
    initial_volume();
    state_open(path, 0);
    state_load();
    const Name name = {u"Installer\\Local.msi"};
    const MemoryFile *file = find_disk(&name);
    CHECK(file && file->archive && file->length == 164 * 1024 * 1024 &&
          file->archive - 1 + file->length == archive_used);
    u8 source[ArchivePage], actual[ArchiveRow];
    unsigned start = file->archive - 1;
    for (unsigned pos = start; pos < archive_used;) {
        unsigned page = pos / ArchivePage, skip = pos % ArchivePage;
        unsigned count = ArchivePage - skip;
        if (count > archive_used - pos)
            count = archive_used - pos;
        CHECK(archive_transfer(Pread, page, 1, actual));
        CHECK(decode(actual + ArchivePage, 4) == archive_crc(page, actual));
        CHECK(exact(Read, 0, source, count));
        for (unsigned j = 0; j < count; ++j)
            CHECK(source[j] == actual[skip + j]);
        pos += count;
    }
    CHECK(transfer(Read, 0, source, 1) == 0);
    quit(0);
}
#include "productusage.h"
void boot(u64 *args) {
    if (args[0] == 3)
        cache_fixture((const char *)args[2], (const char *)args[3]);
    CHECK(args[0] == 1);
    Message delivery_test = {.op = ReadMedia, .n = FileBytes};
    CHECK(delivery_buffer(&delivery_test) == delivery_test.data);
    ++delivery_test.n;
    CHECK(!delivery_buffer(&delivery_test));
    delivery_test.op = ReadPackage;
    delivery_test.n = VolumeBytes;
    CHECK(delivery_buffer(&delivery_test) == transfer_bytes);
    delivery_test.op = ReadImage;
    CHECK(delivery_buffer(&delivery_test) == transfer_bytes);
    ++delivery_test.n;
    CHECK(!delivery_buffer(&delivery_test));
    delivery_test = (Message){.op = WriteLarge, .n = 1};
    CHECK(!delivery_buffer(&delivery_test));
    check_product_usage();
    panel_record();
    wide_directory();
    protect_deployment();
    check_image_review();
    check_service_frames();
    check_deferred_program();
    check_inspection_reader();
    check_staged_service();
    check_package_budget();
    clients = 2;
    disk_now = 1000;
    last_file_index = 9;
    file_count = 1;
    files[0] = (MemoryFile){.name = {{'A'}}, .written = 44, .identity = 9};
    CHECK(resize_contents(files, 4));
    encode(files[0].bytes, 4, 0x12345678);
    Message m = batch();
    append(&m, u"other", u"Docs\\Second", 1);
    CHECK(deploy_volume(&m) == 2);
    unchanged();
    m = batch();
    append(&m, u"A", u"docs\\FIRST", 4);
    CHECK(deploy_volume(&m) == 80);
    unchanged();
    m = batch();
    append(&m, u"A", u"..\\Second", 4);
    CHECK(deploy_volume(&m) == 123);
    unchanged();
    m = batch();
    append(&m, u"Docs\\First", u"Docs\\Second", 4);
    CHECK(deploy_volume(&m) == 2);
    unchanged();
    m = batch();
    append(&m, u"A", u"Docs\\Second", 5);
    CHECK(deploy_volume(&m) == 13);
    unchanged();
    m = batch();
    m.n--;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    m.n++;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    files[0].reservation = volume_capacity;
    CHECK(deploy_volume(&m) == 112);
    unchanged();
    files[0].reservation = 0;
    m = batch();
    content(&m, u"Docs\\Third");
    --m.n;
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    content(&m, u"Docs\\FIRST");
    CHECK(deploy_volume(&m) == 80);
    unchanged();
    m = batch();
    content(&m, u"..\\Third");
    CHECK(deploy_volume(&m) == 123);
    unchanged();
    m = batch();
    unsigned start = m.n;
    content(&m, u"Docs\\Third");
    encode(m.data + start + 4, 4, ~0u);
    CHECK(deploy_volume(&m) == 87);
    unchanged();
    m = batch();
    handles[0][0].file = files;
    opens[0] = 1;
    CHECK(deploy_volume(&m) == 32);
    unchanged();
    opens[0] = 0;
    m.c = 0;
    CHECK(!deploy_volume(&m));
    unchanged();
    Message q = {.op = NetworkQuery, .a = InstallerPort, .b = 2, .c = 0xaa64, .n = 8};
    q.data[0] = 'x';
    q.data[4] = 'y';
    CHECK(!request_valid(&q));
    system_services = network_services = 1;
    CHECK(request_valid(&q));
    q.c |= StagePackageFiles;
    CHECK(!request_valid(&q));
    media_path = "test";
    CHECK(!request_valid(&q));
    archive_capacity = archive_option("4");
    CHECK(request_valid(&q));
    q.c |= StagePackageFiles << 1;
    CHECK(!request_valid(&q));
    Message selection = {.op = NetworkQuery, .a = InstallerPort,
                         .c = 0x8664 | StagePackageFiles | SelectPackageFiles};
    const u16 media[] = u"D:\\Package.msi", option[] = u"+EXTRAS=off";
    selection.b = sizeof media / 2;
    selection.n = sizeof media + sizeof option;
    memcpy(selection.data, media, sizeof media);
    memcpy(selection.data + sizeof media, option, sizeof option);
    CHECK(request_valid(&selection));
    installer_only = 1;
    CHECK(first_host_service() == InstallerPort && !request_valid(&selection));
    CHECK(!request_valid(&q));
    net_host.phase = NetServing;
    Message dns = {.op = ResolveDns, .a = 1, .n = 10, .data = "localhost"};
    CHECK(!net_host_submit(0, &dns) && dns.value == 1062 && !dns.n && !net_host.active);
    for (unsigned i = RoutePort; i < InstallerPort; i++) {
        Message request = {.op = NetworkQuery, .a = i};
        CHECK(!net_host_submit(0, &request) && request.value == 1062 && !net_host.active);
    }
    installer_only = 0;
    net_host.phase = 0;
    CHECK(!first_host_service());
    selection.c &= ~StagePackageFiles;
    CHECK(!request_valid(&selection));
    selection.c |= StagePackageFiles;
    install_service = 1;
    CHECK(!request_valid(&selection));
    install_service = 0;
    selection.data[0] = 'E';
    CHECK(!request_valid(&selection));
    selection.data[0] = 'D';
    selection.data[sizeof media + 2] = 'e';
    CHECK(!request_valid(&selection));
    CHECK(stage_option((const u8 *)u"+", 1) && stage_option((const u8 *)u"A=0", 3));
    CHECK(!stage_option((const u8 *)u"", 0) && !stage_option((const u8 *)u"=v", 2) &&
          !stage_option((const u8 *)u"A=", 2) && !stage_option((const u8 *)u"A=x y", 5) &&
          !stage_option((const u8 *)u"1=1", 3) && !stage_option((const u8 *)u"A=!", 3) &&
          !stage_option((const u8 *)u"A=1=2", 5));
    // Approve each public boolean explicitly. A full installation cannot inherit
    // the stage mode, a different value or an unapproved path.
    Message option_request = {.op = NetworkQuery, .a = InstallerPort,
                              .c = 0x8664 | ApplyInstallOption};
    const u16 property[] = u"APP_9=1";
    option_request.b = sizeof media / 2;
    option_request.n = sizeof media + sizeof property;
    memcpy(option_request.data, media, sizeof media);
    memcpy(option_request.data + sizeof media, property, sizeof property);
    CHECK(!request_valid(&option_request));
    CHECK(!approve_install_option("") && !approve_install_option("A") &&
          !approve_install_option("A=") && !approve_install_option("+A=1") &&
          !approve_install_option("A=X") && !approve_install_option("A=01") &&
          !approve_install_option("ACTION=1") && !approve_install_option("ALLUSERS=1") &&
          !approve_install_option("TRANSFORMS=0") && !approve_install_option("TARGETDIR=1") &&
          !approve_install_option("TAG=1 OTHER=0") && !approve_install_option("App=1"));
    CHECK(approve_install_option("APP_9=1") && !approve_install_option("APP_9=0"));
    CHECK(request_valid(&option_request));
    option_request.c = 0xaa64 | ApplyInstallOption;
    CHECK(request_valid(&option_request));
    option_request.c |= StagePackageFiles;
    CHECK(!request_valid(&option_request));
    option_request.c = 0x8664 | SelectPackageFiles | ApplyInstallOption;
    CHECK(!request_valid(&option_request));
    option_request.c = 0x8664;
    CHECK(!request_valid(&option_request));
    option_request.c |= ApplyInstallOption;
    option_request.data[0] = 'E';
    CHECK(!request_valid(&option_request));
    option_request.data[0] = 'D';
    option_request.data[option_request.n - 4] = '0';
    CHECK(!request_valid(&option_request));
    option_request.data[option_request.n - 4] = '1';
    option_request.data[sizeof media + 1] = 1;
    CHECK(!request_valid(&option_request));
    option_request.data[sizeof media + 1] = 0;
    CHECK(!approve_install_option("APP_9=1") && !approve_install_option("TARGETDIR=1") &&
          !approve_install_option("PATCH=1") && !approve_install_option("HOLD=0 ENABLE=1"));
    CHECK(request_valid(&option_request));
    CHECK(approve_install_option("HOLD=0") && !request_valid(&option_request));
    CHECK(!approve_install_option("THIRD=1"));
    const u16 options[] = u"APP_9=1 HOLD=0";
    memcpy(option_request.data + sizeof media, options, sizeof options);
    option_request.n = sizeof media + sizeof options;
    CHECK(request_valid(&option_request));
    option_request.data[option_request.n - 4] = '1';
    CHECK(!request_valid(&option_request));
    memcpy(option_request.data + sizeof media, u"HOLD=0 APP_9=1", sizeof options);
    CHECK(!request_valid(&option_request));
    second_option = install_option_units = 0;
    char first[75], last[75];
    for (unsigned i = 0; i < 72; ++i) {
        first[i] = 'A';
        last[i] = 'B';
    }
    memcpy(first + 72, "=0", 3);
    CHECK(approve_install_option(first));
    memcpy(last + OptionUnits - 76, "=1", 3);
    CHECK(!approve_install_option(last));
    memcpy(last + OptionUnits - 77, "=1", 3);
    CHECK(approve_install_option(last) && install_option_units == OptionUnits);
    second_option = install_option_units = 0;
    q.c = 0x8664 | StagePackageFiles;
    CHECK(request_valid(&q));
    media_path = 0;
    CHECK(!request_valid(&q));
    archive_capacity = 0;
    q.c = 0x8664;
    q.n = 258;
    CHECK(!request_valid(&q));
    q.n = 8;
    q.data[2] = 1;
    CHECK(!request_valid(&q));
    net_host.phase = NetServing;
    net_host.number = 52;
    net_host.active = InstallerPort + 1;
    net_host.claimed = 1;
    service_group.entries[InstallerPort].status[1] = ServiceRunning;
    archive_transactions();
    channels[0].pending.c = 0xaa64 | StagePackageFiles;
    m = batch();
    deploy_request(1, &m);
    CHECK(m.value == 5 && !net_host.installed);
    unchanged();
    channels[0].pending.c = 0xaa64;
    m = batch();
    deploy_request(0, &m);
    CHECK(m.value == 5);
    unchanged();
    m = batch();
    m.a = 51;
    deploy_request(1, &m);
    CHECK(m.value == 5);
    unchanged();
    m = batch();
    net_host.active = RoutePort + 1;
    deploy_request(1, &m);
    CHECK(m.value == 5);
    unchanged();
    net_host.active = InstallerPort + 1;
    m = batch();
    append(&m, u"A", u"Docs\\Second", 4);
    deploy_request(1, &m);
    CHECK(!m.value && net_host.installed && state_dirty && last_file_index == 12 &&
          volume_used == 12);
    CHECK(file_count == 4 && files[1].directory && files[3].written == 44 &&
          files[2].created == 1000);
    CHECK(files[2].bytes != files[3].bytes && files[0].bytes != files[2].bytes);
    CHECK(decode(files[3].bytes, 4) == 0x12345678);
    files[2].bytes[0] = 0;
    CHECK(files[3].bytes[0] == 0x78 && files[0].bytes[0] == 0x78);
    m = batch();
    deploy_request(1, &m);
    CHECK(m.value == 5 && last_file_index == 12);
    m = (Message){.op = DeployFiles, .a = 52, .c = 1};
    content(&m, u"Docs\\Third");
    CHECK(!deploy_volume(&m) && file_count == 5 && volume_used == 16);
    memset(m.data, 0, m.n);
    CHECK(decode(files[4].bytes, 4) == 0x65432100 && files[4].length == 4 && !files[4].directory &&
          files[4].written == disk_now && files[4].attributes == 0x20);
    quit(0);
}

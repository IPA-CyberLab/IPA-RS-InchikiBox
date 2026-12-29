#include "msistorage.h"
#include "msiselect.h"
#include "msisummary.h"
enum { MsiDatabase = 2, MsiView = 3, MsiSummary = 4, MsiPackage = 5, MsiBooks = 2 };
static Name msi_paths[MsiBooks];
static MsiData *msi_books;
#include "msimedia.h"
static MsiSelect msi_views[MsiHandles];
static void msi_drop(MsiData *db) {
    if (!--db->refs)
        memset(db, 0, sizeof(*db));
}
static void msi_close_package(unsigned slot);
static void msi_close_handle(MsiObject *o) {
    if (o->kind == MsiPackage)
        msi_close_package(o->count);
    else if (o->kind == MsiDatabase || o->kind == MsiSummary)
        msi_drop(msi_books + o->count);
    else if (o->kind == MsiView) {
        MsiSelect *v = msi_views + (o - msi.handles);
        msi_drop(v->db);
        *v = (MsiSelect){0};
    }
    msi_release(o);
}
static u32 msi_read_file(const Name *path, u8 *dest, unsigned capacity, unsigned *length) {
    Message m = {.op = OpenDisk, .a = disk_access(0x80000000), .b = 1, .c = 3};
    put_path(&m, path);
    u64 handle = rpc(&m);
    if (handle == ~0ul)
        return 1619;
    m = (Message){.op = SizeDisk, .value = handle};
    u32 err = 0;
    if (!rpc(&m))
        err = 1619;
    else if (m.b || m.a > capacity)
        err = 50;
    unsigned size = m.a;
    for (unsigned pos = 0; !err && pos < size;) {
        unsigned bytes = size - pos > FileBytes ? FileBytes : size - pos;
        if (binary_read(&m, handle, pos, bytes)) {
            err = 1619;
            break;
        }
        memcpy(dest + pos, m.data, bytes);
        pos += bytes;
    }
    m = (Message){.op = CloseObject, .value = handle};
    if (!rpc(&m))
        return 1619;
    if (!err)
        *length = size;
    return err;
}
static u32 msi_read_book(MsiData *db, const Name *path) {
    unsigned size;
    u32 err = msi_read_file(path, db->file, sizeof(db->file), &size);
    if (err)
        return err;
    return msi_parse(db, size) ? 0 : MsiInvalid;
}
static u32 msi_acquire_book(u64 name, int wide, unsigned *index) {
    if (!name)
        return 87;
    if (msi_media_name(name, wide))
        return msi_media_acquire(index, 1);
    if (!msi_books)
        return 8;
    ResolvedPath path;
    if (!resolve_path(name, wide, 0, &path) || !path.relative.ch[0] || path.trailing)
        return 1619;
    for (unsigned i = 0; i < MsiBooks; i++) {
        MsiData *db = msi_books + i;
        if (db->refs)
            continue;
        db->refs = 1;
        u32 err = msi_read_book(db, &path.relative);
        if (err) {
            msi_drop(db);
            return err;
        }
        msi_paths[i] = path.relative;
        *index = i;
        return 0;
    }
    return 8;
}
static u32 msi_publish_book(unsigned index, unsigned type, u64 out) {
    MsiObject *o = msi_create(type, index);
    if (!o) {
        msi_drop(msi_books + index);
        return 8;
    }
    save(out, 4, o->token);
    return 0;
}
static u32 msi_open_database(u64 name, u64 mode, u64 out, int wide) {
    if (!name || !out)
        return 87;
    access_at(out, 4, W);
    if (mode)
        return 50;
    unsigned index;
    u32 err = msi_acquire_book(name, wide, &index);
    return err ? err : msi_publish_book(index, MsiDatabase, out);
}
static u32 msi_record_result(MsiObject *o, u32 status, u64 out) {
    if (status)
        msi_release(o);
    else
        save(out, 4, o->token);
    return status;
}
static u32 msi_primary(MsiTable *t, u64 out) {
    MsiObject *o = msi_create(MsiRecord, t->keys);
    if (!o)
        return 8;
    u32 err = msi_put_text(o, 0, t->name);
    for (unsigned i = 0, key = 1; !err && i < t->count; i++)
        if (t->columns[i].type & MsiKey)
            err = msi_put_text(o, key++, t->columns[i].name);
    return msi_record_result(o, err, out);
}
#include "msistream.h"
#include "msibinary.h"
#include "msimodify.h"
static u32 msi_view_api(MsiSelect *v, unsigned id, const u64 *a) {
    if (id == ApiMsiViewModify)
        return view_modify(v, a[0], a[1], a[2]);
    if (id == ApiMsiViewGetErrorW)
        return view_get_error(v, a[1], a[2]);
    if (id == ApiMsiViewClose) {
        view_reset(v, a[0]);
        v->active = v->cursor = v->bound = 0;
        return 0;
    }
    if (id == ApiMsiViewExecute) {
        MsiObject *arg = msi_lookup(a[1]);
        if ((u32)a[1] && (!arg || arg->kind != MsiRecord))
            return 6;
        u32 status = v->binary ? msi_execute_stream(v, arg) : sql_execute(v, arg);
        if (!status)
            view_reset(v, a[0]);
        return status;
    }
    int fetch = id == ApiMsiViewFetch;
    u64 out = a[fetch ? 1 : 2];
    if (!out || (!fetch && (u32)a[1] > 1))
        return 87;
    access_at(out, 4, W);
    if (v->binary)
        return msi_stream_row(v, fetch, a[1], out);
    if (fetch) {
        if (!v->active)
            return 1627;
        while (v->cursor < v->table->rows && !sql_matches(v, v->cursor))
            v->cursor++;
        if (v->cursor == v->table->rows) {
            save(out, 4, 0);
            return 259;
        }
    }
    MsiObject *row = msi_create(MsiRecord, v->count);
    if (!row)
        return 8;
    u32 status;
    if (!fetch)
        status = sql_metadata(v, row, a[1]);
    else if (msi_same(v->table->name, MSI_LITERAL("Binary")) && msi_binary_layout(v->table))
        status = msi_binary_row(v, row, v->cursor);
    else
        status = sql_row(v, row, v->cursor);
    if (fetch && !status) {
        view_remember(a[0], row, v->cursor);
        v->cursor++;
    }
    return msi_record_result(row, status, out);
}
static u32 msi_database_api(unsigned id, const u64 *a) {
    if (id == ApiMsiOpenDatabaseW || id == ApiMsiOpenDatabaseA)
        return msi_open_database(a[0], a[1], a[2], id == ApiMsiOpenDatabaseW);
    MsiObject *o = msi_lookup(a[0]);
    if (id == ApiMsiViewGetColumnInfo || id == ApiMsiViewExecute || id == ApiMsiViewFetch ||
        id == ApiMsiViewClose || id == ApiMsiViewModify || id == ApiMsiViewGetErrorW) {
        if (!o || o->kind != MsiView)
            return id == ApiMsiViewGetErrorW ? (u32)-3 : 6;
        return msi_view_api(msi_views + (o - msi.handles), id, a);
    }
    int valid = o && o->kind == MsiDatabase;
    if (id == ApiMsiGetDatabaseState)
        return valid ? 0 : ~0u;
    int persistent =
        id == ApiMsiDatabaseIsTablePersistentW || id == ApiMsiDatabaseIsTablePersistentA;
    if (!valid)
        return persistent ? 3 : 6;
    if (!a[1] || (!persistent && !a[2]))
        return persistent ? 3 : 87;
    if (!persistent)
        access_at(a[2], 4, W);
    MsiData *db = msi_books + o->count;
    int wide = id == ApiMsiDatabaseOpenViewW || id == ApiMsiDatabaseGetPrimaryKeysW ||
               id == ApiMsiDatabaseIsTablePersistentW;
    unsigned n;
    u32 status = msi_read_text(a[1], wide, &n);
    if (status)
        return persistent ? 3 : status;
    MsiText text = {msi.scratch, n};
    if (persistent)
        return msi_query_table(db, text) ? 1 : 2;
    if (id == ApiMsiDatabaseGetPrimaryKeysW || id == ApiMsiDatabaseGetPrimaryKeysA) {
        MsiTable *t = msi_query_table(db, text);
        return t ? msi_primary(t, a[2]) : 1628;
    }
    if (id != ApiMsiDatabaseOpenViewW && id != ApiMsiDatabaseOpenViewA)
        fail("unsupported MSI database operation", id);
    MsiSelect select;
    if (!sql_parse(&select, db, text) && !msi_select_stream(&select, db, text))
        return MsiSyntax;
    if (!select.binary && o->count == MsiBooks && !select.table->data) {
        status = msi_catalog_load(msi_external, db, select.table);
        if (status)
            return status;
        // String literals are bound by string ID. Resolve again after the
        // selected table has brought those strings into the worker.
        if (!sql_parse(&select, db, text))
            return MsiSyntax;
    }
    MsiObject *view = msi_create(MsiView, 0);
    if (!view)
        return 8;
    db->refs++;
    msi_views[view - msi.handles] = select;
    save(a[2], 4, view->token);
    return 0;
}

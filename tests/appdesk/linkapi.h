// Hand-written shell link declarations for our desktop programs.
typedef struct {
    Word first, last;
} DeskId;
typedef struct DeskLink DeskLink;
typedef struct DeskFile DeskFile;
typedef struct {
    U (*query)(DeskLink *, const DeskId *, void *);
    void *add;
    U (*release)(DeskLink *);
    U (*path)(DeskLink *, W *, int, H, U);
    void *ids[2];
    U (*description)(DeskLink *, W *, int);
    U (*set_description)(DeskLink *, const W *);
    U (*folder)(DeskLink *, W *, int);
    void *set_folder;
    U (*arguments)(DeskLink *, W *, int);
    void *other[3];
    U (*show)(DeskLink *, int *);
    void *set_show;
    U (*icon)(DeskLink *, W *, int, int *);
    void *properties[3];
    U (*set_path)(DeskLink *, const W *);
} DeskLinkTable;
struct DeskLink {
    const DeskLinkTable *v;
};
typedef struct {
    void *identity[2];
    U (*release)(DeskFile *);
    void *class_id, *dirty;
    U (*load)(DeskFile *, const W *, U);
    U (*save)(DeskFile *, const W *, int);
    U (*complete)(DeskFile *, const W *);
} DeskFileTable;
struct DeskFile {
    const DeskFileTable *v;
};
typedef struct {
    U size, mask;
    H owner;
    const W *verb, *file, *parameters, *directory;
    int show;
    H instance, id_list, class_name, class_key;
    U key;
    H icon, process;
} DeskOpen;
_Static_assert(sizeof(DeskOpen) == 112 && __builtin_offsetof(DeskLinkTable, icon) == 128 &&
                   __builtin_offsetof(DeskLinkTable, set_path) == 160 &&
                   __builtin_offsetof(DeskFileTable, load) == 40,
               "Windows Shell Link ABI");
API U CoInitializeEx(H, U);
API void CoUninitialize(void);
API U CoCreateInstance(const DeskId *, H, U, const DeskId *, void *);
API int ShellExecuteExW(DeskOpen *);
#define LINK_ROOT L"C:\\Inchiki\\"

// Only our own test files have identifiers. The DLL owns the directory
// layout. The application exchanges indices, copied text and a row count.
enum { Total = 8, Column = 32 };
typedef struct {
    W name[Column], owner[Column], detail[Column];
} Ticket;
#ifdef BUILD_CATALOG
#define PUBLIC __declspec(dllexport)
#else
#define PUBLIC __declspec(dllimport)
#endif
PUBLIC H CatalogModule(void);
PUBLIC int PrepareFiles(void);
PUBLIC int ListFiles(U, Ticket *);
PUBLIC int MoveTicket(U, U);

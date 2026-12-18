typedef unsigned long size_t;
extern int snprintf(char *, size_t, const char *, ...);
extern size_t strlen(const char *);
extern void qsort(void *, size_t, size_t, int (*)(const void *, const void *));

static int g_ctor;
__attribute__((constructor)) static void ctor(void) { g_ctor = 7; }

static int cmp(const void *a, const void *b) { return *(const int *) a - *(const int *) b; }
static int twice(int x) { return 2 * x; }
typedef int (*fn_t)(int);
static fn_t table[] = {twice};

static int streq(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

int get_ctor(void) { return g_ctor; }

int test_entry(void) {
    int fails = 0;
    char b[64];
    int n = snprintf(b, sizeof(b), "%d-%s-%.1f-%ld", 5, "x", 2.5, 4000000000L);
    if (n != 18 || !streq(b, "5-x-2.5-4000000000") || strlen(b) != 18) fails |= 1;
    int v[4] = {4, 2, 3, 1};
    qsort(v, 4, sizeof(int), cmp);
    if (v[0] != 1 || v[1] != 2 || v[2] != 3 || v[3] != 4) fails |= 2;
    if (g_ctor != 7) fails |= 4;
    if (table[0](21) != 42) fails |= 8;
    return fails;
}

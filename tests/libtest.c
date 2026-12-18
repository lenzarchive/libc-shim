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

typedef unsigned long pthread_t_;
typedef struct { int v[10]; } mutex_t;
extern int pthread_create(pthread_t_ *, const void *, void *(*)(void *), void *);
extern int pthread_join(pthread_t_, void **);
extern int pthread_mutex_lock(mutex_t *);
extern int pthread_mutex_unlock(mutex_t *);
extern double sin(double);
extern double sqrt(double);
extern double pow(double, double);
extern double strtod(const char *, char **);

static mutex_t mu;
static int counter;

static void *worker(void *a) {
    for (int i = 0; i < 1000; i++) {
        pthread_mutex_lock(&mu);
        counter++;
        pthread_mutex_unlock(&mu);
    }
    return a;
}

int thread_test(void) {
    pthread_t_ t[4];
    for (long i = 0; i < 4; i++)
        if (pthread_create(&t[i], 0, worker, (void *) i) != 0) return 1;
    for (long i = 0; i < 4; i++) {
        void *r = 0;
        if (pthread_join(t[i], &r) != 0 || r != (void *) i) return 2;
    }
    return counter == 4000 ? 0 : 3;
}

int math_test(void) {
    double s = sin(0.0), r = sqrt(16.0), p = pow(2.0, 10.0), d = strtod("2.5", 0);
    return (s == 0.0 && r == 4.0 && p == 1024.0 && d == 2.5) ? 0 : 1;
}

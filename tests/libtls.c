static __thread int a = 5;
static __thread int b[4] = {1, 2, 3, 4};
int tls_test(void) {
    a += 2;
    b[2] += 10;
    return a * 100 + b[2];
}

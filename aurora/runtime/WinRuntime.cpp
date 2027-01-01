#include "runtime/bootstrap.h"

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    aurora::BootstrapOptions opts;
    return aurora::BootstrapRun(opts);
}
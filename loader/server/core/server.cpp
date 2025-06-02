#include "server_setup.hpp"
#include "pretty_print.hpp"

int main() {

    if (!server::init()) {
        pretty::warn("failed to initialize server");
        return -1;
    }

    pretty::neutral("waiting for clients");

    while (true) {
        server::client_setup();
    }

    server::cleanup();

    return 0;
}

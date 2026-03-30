#include "input.h"

#include <argp.h>

static struct argp_option options[] = {
    {"username", 'u', "USERNAME", 0, "MQTT username", 0},
    {"password", 'p', "PASSWORD", 0, "MQTT password", 0},
    {"ca", 'c', "CA", 0, "Path to a file containing the PEM encoded trusted CA certificate files", 0},
    {"client_cert", 'e', "CLIENT_CERT", 0, "Path to a file containing the PEM encoded certificate file for this client", 0},
    {"key", 'k', "KEY", 0, "Path to a file containing the PEM encoded private key for this client", 0},
    { 0 }
};

static int parse_opt (int key, char *arg, struct argp_state *state) {
    struct login* data = state->input;

    switch (key) {
        case 'u': data->username = arg; break;
        case 'p': data->password = arg; break;
        case 'c': data->ca = arg; break;
        case 'e': data->client_ca = arg; break;
        case 'k': data->client_key = arg; break;
    }
    
    return 0;
}

static struct argp argp = {options, parse_opt, 0, 0, 0, 0, 0 };

int take_args(int argc, char** argv, struct login* data) {
    error_t err = argp_parse (&argp, argc, argv, 0, 0, data);

    if (err != 0) {
        return -1;
    }

    return 0;
}
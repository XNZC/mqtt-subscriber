#ifndef INPUT_H
#define INPUT_H

struct login {
    char* username;
    char* password;
    char* ca;
    char* client_ca;
    char* client_key;
};

int take_args(int argc, char** argv, struct login* data);

#endif
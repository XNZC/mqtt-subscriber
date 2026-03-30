#ifndef UCIH_H
#define UCIH_H

#include <stdbool.h>

struct n_topics {
    struct topics* topic;
    struct n_topics* next;
    bool insert;
};

struct topics {
    char topic[128];
    struct topics* next;
};

struct recipients {
    char recipient[128];
    bool keep;
    struct recipients* next;
};

struct events {
    char topic[128];
    char parameter[128];
    char comparison[128];
    char email[128];
    char type[13];
    char operator[3];
    struct recipients* recipients;
    struct events* next;
};

int init_uci();
int parse_config(struct topics** topics, struct n_topics** n_topics, struct events** events);
void free_topic(struct topics** topics, struct topics* topic);
void free_ntopics(struct n_topics* first);
void cleanup_uci(struct topics* topics, struct n_topics* n_topics, struct events* events);

#endif /* UCIH_H */
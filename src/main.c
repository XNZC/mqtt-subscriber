#include <stdlib.h>
#include <signal.h>
#include <stdio.h>

#include "input.h"
#include "mosq.h"
#include "config.h"

static int rc = 0;


static void signal_handler(){
    rc = 1;
}
 
static inline void change_subscriptions(struct topics** topics, struct n_topics* n_topics) {
    struct n_topics* tmp = n_topics;

    for (; tmp != NULL; tmp = tmp->next) {

        if (tmp->insert == true) {
            subscribe_mosquitto(tmp->topic->topic);
        }
        else {
            unsubscribe_mosquitto(tmp->topic->topic);
            free_topic(topics, tmp->topic);
        }
    }
}

int main(int argc, char** argv){
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    struct login login = { .username = NULL, .password = NULL, .ca = NULL, .client_ca = NULL, .client_key = NULL };
    take_args(argc, argv, &login);

    struct topics* topics = NULL;
    struct n_topics* n_topics = NULL;
    struct events* events = NULL;

    int err = init_mosquitto(&login, events);
    if (err != 0) {
        exit(EXIT_FAILURE);
    }

    err = init_uci();
    if (err != 0) {
        cleanup_mosquitto();
        exit(EXIT_FAILURE);
    }

    err = start_mosquitto();
    if (err != 0) {
        exit(EXIT_FAILURE);
    }

    while (rc == 0) {
        err = parse_config(&topics, &n_topics, &events);
        if (err != 0) {
            cleanup_mosquitto();
            cleanup_uci(topics, n_topics, events);
            exit(EXIT_FAILURE);
        }

        change_subscriptions(&topics, n_topics);

        free_ntopics(n_topics);
        n_topics = NULL;
    }

    cleanup_mosquitto();
    cleanup_uci(topics, n_topics, events);
    exit(EXIT_SUCCESS);
}
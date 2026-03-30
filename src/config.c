#include "config.h"
#include "log.h"

#include <uci.h>
#include <stdlib.h>
#include <string.h>

#define NAME "mqtt-subscriber.config"
#define DEL " "

/* --- */

static void cleanup_topics(struct topics* topics);
static int insert_ntopic(struct n_topics** n_topics, bool insert, struct topics* topic);
static struct topics* insert_topic(struct topics** topics, char* name);
static int handle_topics(struct uci_section* section, struct topics** topics, struct n_topics** n_topics);

void free_topic(struct topics** topics, struct topics* topic);
void free_recipients(struct recipients* recipients, bool force);
void free_event(struct events** events, struct events* event);
void free_events(struct events* events, bool force);
void free_ntopics(struct n_topics* first);

int parse_config(struct topics** topics, struct n_topics** n_topics, struct events** events);
int init_uci();
void cleanup_uci(struct topics* topics, struct n_topics* n_topics, struct events* events);

static inline struct topics* get_topics(struct uci_section* section);
static inline int get_removed_topics(struct topics** topics, struct n_topics** n_topics, struct topics* uci_topics);
static inline int get_new_topics(struct topics** topics, struct n_topics** n_topics, struct topics* uci_topics);


static struct uci_context* context;
static struct uci_package* pkg;
/* --- */


static struct topics* insert_topic(struct topics** topics, char* name) {
    struct topics* topic = (struct topics*) malloc(sizeof(struct topics));
    if (topic == NULL) {
        create_log("[CONFIG] - Failed to allocate memory\n", NULL, 0);
        return NULL;
    }
    strncpy(topic->topic, name, 127);
    topic->next = NULL;

    if ((*topics) == NULL) {
        (*topics) = topic;
        return topic;
    }

    struct topics* tmp = (*topics);

    for (; tmp != NULL; tmp = tmp->next) {
        if (tmp->next != NULL) {
            continue;
        }

        tmp->next = topic;
        break;
    }

    return topic;
}

static int insert_ntopic(struct n_topics** n_topics, bool insert, struct topics* topic) {
    struct n_topics* ntopic = (struct n_topics*) malloc(sizeof(struct n_topics));
    if (ntopic == NULL) {
        create_log("[CONFIG] - Failed to allocate memory\n", NULL, 0);
        return -1;
    }
    ntopic->topic = topic;
    ntopic->next = NULL;
    ntopic->insert = insert;

    struct n_topics* tmp = (*n_topics);
    if (tmp == NULL) {
        (*n_topics) = ntopic;
        return 0;
    }

    for (; tmp != NULL; tmp = tmp->next) {
        if (tmp->next != NULL) {
            continue;
        }

        tmp->next = ntopic;
        break;
    }

    return 0;
}

static inline struct topics* get_topics(struct uci_section* section) { 
    struct topics* first = NULL;
    
    struct uci_element* section_element;
    struct uci_element* list_element;
    struct uci_option* option;

    uci_foreach_element(&section->options, section_element) {
        if (section_element->type != UCI_TYPE_OPTION || strcmp(section_element->name, "collection") != 0) {
            continue;
        }

        option = uci_to_option(section_element);
        uci_foreach_element(&option->v.list, list_element) {
            if (insert_topic(&first, list_element->name) == NULL) {
                return NULL;
            }
        }
    }
    
    return first;
}

static inline int get_removed_topics(struct topics** topics, struct n_topics** n_topics, struct topics* uci_topics) {
    struct topics* last = (*topics);

    for (struct topics* topic = (*topics); topic != NULL; topic = topic->next) {
        bool exists = false;

        for (struct topics* tmp = uci_topics; tmp != NULL; tmp = tmp->next) {
            last = tmp;
            if (strcmp(tmp->topic, topic->topic) == 0) {
                exists = true;
                break;
            }
        }

        if (exists == true) {
            continue;
        }

        last->next = topic->next;

        if (insert_ntopic(n_topics, false, topic) != 0) {
            cleanup_topics(uci_topics);
            return -1;
        }
    }

    return 0;
}

static inline int get_new_topics(struct topics** topics, struct n_topics** n_topics, struct topics* uci_topics) {
    for (struct topics* topic = uci_topics; topic != NULL; topic = topic->next) {
        bool exists = false;

        for (struct topics* tmp = (*topics); tmp != NULL; tmp = tmp->next) {
            if (strcmp(tmp->topic, topic->topic) == 0) {
                exists = true;
                break;
            }
        }

        if (exists == false) {
            struct topics* new_topic = insert_topic(topics, topic->topic);
            if (new_topic == NULL) {
                return -1;
            }
            
            if (insert_ntopic(n_topics, true, new_topic) == -1) {
                cleanup_topics(uci_topics);
                return -1;
            }
        }
    }   

    return 0;
}

static int handle_topics(struct uci_section* section, struct topics** topics, struct n_topics** n_topics) {
    struct topics* uci_topics = get_topics(section);

    if (get_removed_topics(topics, n_topics, uci_topics) == -1) {
        return -1;
    }

    if (get_new_topics(topics, n_topics, uci_topics) == -1) {
        return -1;
    }

    cleanup_topics(uci_topics);
    return 0;
}

static inline int insert_recipients(struct events** event, struct uci_option* option) {
    struct recipients* recipients = NULL;
    struct recipients* tmp = recipients;

    struct uci_element* element;
    uci_foreach_element(&option->v.list, element) {
        struct recipients* recipient = (struct recipients*) malloc(sizeof(struct recipients));

        if (recipient == NULL) {
            create_log("[CONFIG] - Failed to allocate memory\n", NULL, 0);
            return -1;
        }
        strncpy(recipient->recipient, element->name, 127);

        if (recipients == NULL) {
            tmp = recipient;
            recipients = recipient;
            recipient->keep = false;
            continue;
        }

        tmp->next = recipient;
        tmp = recipient;
    }

    tmp->next = NULL;
    (*event)->recipients = recipients;
    return 0;
}

static inline struct events* insert_event(struct events** events) {
    struct events* event = (struct events*) malloc(sizeof(struct events));
    if (event == NULL) {
        create_log("[CONFIG] - Failed to allocate memory\n", NULL, 0);
        return NULL;
    }

    if ((*events) == NULL) {
        (*events) = event;
        return event;
    }

    struct events* tmp = (*events);

    for (; tmp != NULL; tmp = tmp->next) {
        if (tmp->next != NULL) {
            continue;
        }

        tmp->next = event;
        break;
    }

    return event;
}

static int get_event_data(struct uci_section* section, struct events** events) {
    struct uci_element* section_element;
    struct uci_option* option;

    struct events* event = insert_event(events);
    if (event == NULL) {
        return -1;
    }

    uci_foreach_element(&section->options, section_element) {
        if (section_element->type != UCI_TYPE_OPTION) {
            continue;
        }

        option = uci_to_option(section_element);
        if (strcmp(section_element->name, "recipients") == 0) {
            if (insert_recipients(&event, option) == -1) {
                return -1;
            }
            continue;
        }

        if (strcmp(section_element->name, "topic") == 0) {
            strncpy(event->topic, option->v.string, 127);
            continue;
        }

        if (strcmp(section_element->name, "parameter") == 0) {
            strncpy(event->parameter, option->v.string, 127);
            continue;
        }

        if (strcmp(section_element->name, "type") == 0) {
            strncpy(event->type, option->v.string, 12);
            continue;
        }

        if (strcmp(section_element->name, "operator") == 0) {
            strncpy(event->operator, option->v.string, 2);
            continue;
        }

        if (strcmp(section_element->name, "comparison") == 0) {
            strncpy(event->comparison, option->v.string, 127);
            continue;
        }

        if (strcmp(section_element->name, "email") == 0) {
            strncpy(event->email, option->v.string, 127);
            continue;
        }
    }

    return 0;
}

static inline void del_events(struct events** events, struct events* config) {
    struct events* event = (*events);
    for (; event != NULL; event = event->next) {
        bool exists = false;

        for (struct events* c_event = config; c_event != NULL; c_event = c_event->next) {
            if (strcmp(c_event->comparison, event->comparison) != 0 || strcmp(c_event->email, event->email) != 0 ||
                strcmp(c_event->operator, event->operator) != 0 || strcmp(c_event->parameter, event->parameter) != 0 ||
                strcmp(c_event->topic, event->topic) != 0 || strcmp(c_event->type, event->type) != 0) {

                exists = true;
                break;
            }
        }

        if (exists == false) {
            free_event(events, event);
        }
    }
}

static inline int copy_n_insert_event(struct events** events, struct events* config) {
    struct events* last = (*events);
    for (; last != NULL; last = last->next) {}

    struct events* event = (struct events*) malloc(sizeof(struct events));
    if (event == NULL) {
        return -1;
    }
    
    strncpy(event->comparison, config->comparison, 127);
    strncpy(event->topic, config->topic, 127);
    strncpy(event->parameter, config->parameter, 127);
    strncpy(event->email, config->email, 127);
    strncpy(event->type, config->type, 12);
    strncpy(event->operator, config->type, 2);
    event->next = NULL;
    config->recipients->keep = true;
    event->recipients = config->recipients;
    last->next = event;

    return 0;
}

static inline int add_new_events(struct events** events, struct events* config) {
    if ((*events) == NULL) {
        (*events) = config;
        return 1;
    }

    for (struct events* c_event = config; c_event != NULL; c_event = c_event->next) {
        bool exists = false;

        for (struct events* event = (*events); event != NULL; event = event->next) {
            if (strcmp(c_event->comparison, event->comparison) != 0 || strcmp(c_event->email, event->email) != 0 ||
                strcmp(c_event->operator, event->operator) != 0 || strcmp(c_event->parameter, event->parameter) != 0 ||
                strcmp(c_event->topic, event->topic) != 0 || strcmp(c_event->type, event->type) != 0) {

                exists = true;
                break;
            }
        }

        if (exists == false) {
            return copy_n_insert_event(events, config);
        }
    }

    return 0;
}

int parse_config(struct topics** topics, struct n_topics** n_topics, struct events** events) {
    struct uci_element* element;
    struct uci_section* section;

    if (uci_load(context, "./files/mqtt-subscriber.config", &pkg) != UCI_OK) {
        create_log("[LIBUCI] - Failed to load config file", NULL, 0);
        return -1;
    }

    struct events* config_events = NULL;
    uci_foreach_element(&pkg->sections, element) {
        section = uci_to_section(element);

        if (strcmp(section->type, "topics") == 0) {

            if (handle_topics(section, topics, n_topics) == -1) {
                uci_unload(context, pkg);
                return -1;
            }

        }

        if (strcmp(section->type, "event") == 0) {
            if (get_event_data(section, &config_events) == -1) {
                uci_unload(context, pkg);
                return -1;
            }
        }
    }
    uci_unload(context, pkg);

    del_events(events, config_events);

    int err = add_new_events(events, config_events);
    if (err == 0) {
        free_events(config_events, false);
    }
    else if (err == -1) {
        return -1;
    }
    
    return 0;
}



int init_uci() {
    context = uci_alloc_context();

    if (context == NULL) {
        create_log("[LIBUCI] - Failed to allocate context", NULL, 0);
        return -1;
    }
    create_log("[LIBUCI] - ", "Allocated LIBUCI context", -1);

    return 0;
}

static void cleanup_topics(struct topics* topics) {
    struct topics* tmp = topics;

    if (tmp == NULL) {
        return;
    }
    
    for (; tmp != NULL; ) {
        tmp = topics->next;
        free(topics);
        topics = tmp;
    }
}

void free_ntopics(struct n_topics* first) {
    struct n_topics* tmp = first;

    if (tmp == NULL) {
        return;
    }

    for (; tmp != NULL; ) {
        tmp = first->next;
        free(first);
        first = tmp;
    }
}

void free_topic(struct topics** topics, struct topics* topic) {
    for (struct topics* tmp = (*topics); tmp != NULL; tmp = tmp->next) {
        if (tmp->next != topic) {
            continue;
        }

        tmp->next = topic->next;
        free(topic);
    }
}

void free_event(struct events** events, struct events* event) {
    for (struct events* tmp = (*events); tmp != NULL; tmp = tmp->next) {
        if (tmp->next != event) {
            continue;
        }

        tmp->next = event->next;
        free_recipients(event->recipients, true);
        free(event);
    }
}

void free_recipients(struct recipients* recipients, bool force) {
    struct recipients* tmp = recipients;

    if (tmp == NULL) {
        return;
    }

    if (force == false && tmp->keep == true) {
        return;
    }

    for (; tmp != NULL; ) {
        tmp = recipients->next;
        free(recipients);
        recipients = tmp;
    }
}

void free_events(struct events* events, bool force) {
    struct events* tmp = events;

    if (tmp == NULL) {
        return;
    }

    for (; tmp != NULL; ) {
        tmp = events->next;
        free_recipients(events->recipients, force);
        free(events);
        events = tmp;
    }
}

void cleanup_uci(struct topics* topics, struct n_topics* n_topics, struct events* events) {
    cleanup_topics(topics);
    free_ntopics(n_topics);
    free_events(events, true);
    uci_free_context(context);
}
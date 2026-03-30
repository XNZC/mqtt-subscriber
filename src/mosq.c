#include "mosq.h"
#include "db.h"
#include "log.h"

#include <mosquitto.h>
#include <stdbool.h>
#include <stdio.h>
#include <errno.h> 
#include <string.h>
#include <stdlib.h>

/* --- */

int init_mosquitto(struct login* login, struct events* events);
int start_mosquitto();
int subscribe_mosquitto(char* topic);
int unsubscribe_mosquitto(char* topic);
void cleanup_mosquitto();

static inline int err_check(char* function, int err);

static void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg);
static void on_connect(struct mosquitto *mosq, void *obj, int reason_code);
static void on_disconnect(struct mosquitto *mosq, void *obj, int reason_code);
static void on_subscribe(struct mosquitto *mosq, void *obj, int mid, int qos_count, const int *granted_qos);
static void on_unsubscribe(struct mosquitto *mosq, void *obj, int mid);

static int rc = 0;
static struct mosquitto* mosq = NULL;

/* --- */

int init_mosquitto(struct login* login, struct events* events) {
    if (err_check("MOSQUITTO LIB INIT", mosquitto_lib_init()) != 0) {
        create_log("[MOSQUITTO LIB INIT] - ", "Failed to initialize mosquitto lib", 0);
        return -1;
    }

    mosq = mosquitto_new(NULL, true, events);
    if (mosq == NULL) {
        create_log("[MOSQUITTO INIT] - Errno", strerror(errno), 0);
        cleanup_mosquitto();
        return -1;
    }
    create_log("[MOSQUITTO] - ", "Initialized mosquitto", -1);

    int err;

    if (login->username != NULL && login->password != NULL) {
        err = err_check("MOSQUITTO LOGIN", mosquitto_username_pw_set(mosq, login->username, login->password));
        
        if (err != 0) {
            cleanup_mosquitto();
            return -1;
        }

        create_log("[MOSQUITTO LOGIN] - ", "Login set", -1);
    }
 

    if (login->ca != NULL) {
        err = err_check("MOSQUITTO TLS", mosquitto_tls_set(mosq, login->ca, NULL, login->client_ca, login->client_key, NULL));

        if (err != 0) {
            cleanup_mosquitto();
            return -1;
        }

        create_log("[MOSQUITTO TLS] - ", "TLS set", -1);
    }

    mosquitto_connect_callback_set(mosq, on_connect);
    mosquitto_disconnect_callback_set(mosq, on_disconnect);
    mosquitto_subscribe_callback_set(mosq, on_subscribe);
    mosquitto_unsubscribe_callback_set(mosq, on_unsubscribe);
    mosquitto_message_callback_set(mosq, on_message);

    err = init_sqlite();
    if (err != 0) {
        cleanup_mosquitto();
        return -1;
    }

    return 0;
}

int start_mosquitto(){
    if (err_check("MOSQUITTO CONNECT", mosquitto_connect(mosq, MQTT_HOSTNAME, MQTT_PORT, 60)) != 0) {
        cleanup_mosquitto();
        return -1;
    }

    if (err_check("MOSQUITTO START", mosquitto_loop_start(mosq)) != 0) {
        cleanup_mosquitto();
        return -1;
    }
    create_log("[MOSQUITTO] - ", "Started mosquitto thread", -1);

    return 0;
}

int subscribe_mosquitto(char* topic){
    if (err_check("MOSQUITTO SUBSCRIBE", mosquitto_subscribe(mosq, NULL, topic, 0)) != 0) {
        return -1;
    }

    return 0;
}

int unsubscribe_mosquitto(char* topic) {
    if (err_check("MOSQUITTO UNSUBSCRIBE", mosquitto_unsubscribe(mosq, NULL, topic)) != 0) {
        return -1;
    }

    return 0;
}

void cleanup_mosquitto() {
    rc = 1;

    if (mosq != NULL) {
        mosquitto_loop_stop(mosq, true);
        mosquitto_destroy(mosq);
    }

    cleanup_sqlite();
}

static inline int is_current_event(char* event_topic, char* event_parameter, char* topic){
    char buf[128] = "";
    strncpy(topic, buf, 127);

    char* token = strtok(buf, "/");
    if (strcmp(event_topic, token) != 0) {
        return -1;
    }

    token = strtok(NULL, "/");
    if (strcmp(event_parameter, token) != 0) {
        return -1;
    }

    return 0;
}

static inline bool numeric_compare(struct events* event, char* payload) {
    char* payload_ptr = NULL;
    char* event_ptr = NULL;

    long int event_value = strtol(event->comparison, &event_ptr, 10);
    long int payload_value = strtol(payload, &payload_ptr, 10);

    if ((payload_ptr == payload || *payload_ptr != '\0') || (event_ptr == event->comparison || *event_ptr != '\0')) {
        create_log("[EVENT ERR] - Comparison value is invalid, parameter: ", event->parameter, 0);
        return false;
    }

    if (strcmp(event->operator, "==") == 0) { return (event_value == payload_value); }
    if (strcmp(event->operator, "!=") == 0) { return (event_value != payload_value); }
    if (strcmp(event->operator, ">") == 0) { return (event_value > payload_value); }
    if (strcmp(event->operator, "<") == 0) { return (event_value < payload_value); }
    if (strcmp(event->operator, ">=") == 0) { return (event_value >= payload_value); }
    if (strcmp(event->operator, "<=") == 0) { return (event_value <= payload_value); }

    create_log("[EVENT ERR] - Operator is invalid, parameter: ", event->parameter, 0);
    return false;
}

static inline bool alphanumeric_compare(struct events* event, char* payload) {
    int e = strcmp(event->operator, "==");
    if (e != 0 && strcmp(event->operator, "!=") != 0) {
        create_log("[EVENT ERR] - Operator is invalid, parameter: ", event->parameter, 0);
        return false;
    }

    return (e == 0) ? (strcmp(event->comparison, payload) == 0) : (strcmp(event->comparison, payload) != 0);
}

static inline bool compare_against(struct events* event, char* payload, int len) {
    (void) len;

    int comparison_type = strcmp(event->type, "alphanumeric");
    if (comparison_type != 0 && strcmp(event->type, "numeric") != 0) {
        create_log("[EVENT ERR] - Comparison type is invalid, parameter: ", event->parameter, 0);
        return false;
    }
 
    if (comparison_type == 0) {
        return alphanumeric_compare(event, payload);
    }

    return numeric_compare(event, payload);
}

static inline void check_for_events(struct events* events, const struct mosquitto_message* msg) {
    if (events == NULL) {
        return;
    }

    for (struct events* tmp = events; tmp != NULL; tmp = tmp->next) {
        if (is_current_event(tmp->topic, tmp->parameter, msg->topic) != 0) {
            continue;
        }

        if (!compare_against(tmp, msg->payload, msg->payloadlen)) {
            return;
        }

        //send email
        fprintf(stderr, "EVENT\n");
        break;
    }
}

static void on_message(struct mosquitto *mosq, void *userdata, const struct mosquitto_message *msg){
    (void) mosq;
    check_for_events((struct events*) userdata, msg);
    write_to_sqlite(msg->topic, (char*)msg->payload);
}

static void on_connect(struct mosquitto *mosq, void *obj, int reason_code){
    (void) mosq;
    (void) obj;
    (void) reason_code;

    create_log("[MOSQUITTO] - ", "Connected to broker", -1);
}

static void on_disconnect(struct mosquitto *mosq, void *obj, int reason_code){
    (void) mosq;
    (void) obj;

    char buf[5];
    snprintf(buf, 4, "%d", reason_code);

    create_log("[MOSQUITTO] - Disconnected from broker, rc: ", buf, -1);
}

static void on_subscribe(struct mosquitto *mosq, void *obj, int mid, int qos_count, const int *granted_qos){
    (void) mid;
    (void) obj;
    (void) mosq;
    (void) qos_count;
    (void) granted_qos;

    create_log("[MOSQUITTO] - Subscribed to a new topic", NULL, -1);
}

static void on_unsubscribe(struct mosquitto *mosq, void *obj, int mid){
    (void) mid;
    (void) obj;
    (void) mosq;

    create_log("[MOSQUITTO] - Unsubscribed from a topic", NULL, -1);
}

static inline int err_check(char* function, int err) {
    char buffer[128];
    snprintf(buffer, 127, "[%s] - ", function);

    switch (err) {
        case MOSQ_ERR_SUCCESS:
            return 0;
        case MOSQ_ERR_INVAL:
            create_log(buffer, "Input parameters were invalid", 0);
            break;
        case MOSQ_ERR_NOMEM:
            create_log(buffer, "Out of memory", 0);
            break;
        case MOSQ_ERR_ERRNO:
            create_log(buffer, strerror(errno), 0);
            break;
        case MOSQ_ERR_NO_CONN:
            create_log(buffer, "The client isn't connected to a broker", 0);
            break;
        case MOSQ_ERR_MALFORMED_UTF8:
            create_log(buffer, "The topic is not valid UTF-8", 0);
            break;
        case MOSQ_ERR_NOT_SUPPORTED:
            create_log(buffer, "Thread support is not available", 0);
            break;
        default:
            create_log(buffer, "Unknown error", 0);
            break;
    }

    return -1;
}
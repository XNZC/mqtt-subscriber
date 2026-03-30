#ifndef MOSQ_H
#define MOSQ_H

#define MQTT_PORT 1883
#define MQTT_HOSTNAME "localhost"

#include "input.h"
#include "config.h"

int init_mosquitto(struct login* login, struct events* events);
int start_mosquitto();
int subscribe_mosquitto(char* topic);
int unsubscribe_mosquitto(char* topic);
void cleanup_mosquitto();

#endif /* MOSQ_H */
#include "log.h"

#include <stdio.h>
#include <unistd.h>
#include <syslog.h>

#define NAME "MQTT-Subscriber"

void create_log(const char* msg, const char* err, int is_err) {
    openlog(NAME, LOG_CONS | LOG_NDELAY, LOG_LOCAL0);
    
    int e = (is_err == 0) ? LOG_ERR : LOG_INFO;

    if (err == NULL) {
        syslog(e, "%s\n", msg);
    }
    else {
        syslog(e, "%s %s\n", msg, err);
    }
    
    closelog();
}
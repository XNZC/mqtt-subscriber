#include "db.h"
#include "log.h"

#include <stdlib.h>
#include <sqlite3.h>
#include <time.h>
#include <stdio.h>

#define FILE "/tmp/MQTT_Subscriber.db"

#define TABLE_QUERY "CREATE TABLE IF NOT EXISTS messages(   \
                     id INTEGER PRIMARY KEY,                \
                     topic TEXT NOT NULL,                   \
                     message TEXT NOT NULL,                 \
                     date TEXT NOT NULL);"               

/* --- */

int init_sqlite();
void cleanup_sqlite();
int write_to_sqlite(char* topic, char* message);

static struct sqlite3* db = NULL;

/* --- */

int init_sqlite() {
    int err = sqlite3_open("MQTT_Subscriber.db", &db);
    if (err != SQLITE_OK) {
        create_log("[SQLITE] - ", sqlite3_errmsg(db), 0);
        return -1;
    }


    char* msg;
    err = sqlite3_exec(db, TABLE_QUERY, 0, 0, &msg);

    if (err != SQLITE_OK) {
        create_log("[SQLITE] - ", msg, 0);
        sqlite3_free(msg);
        return -1;
    }
    create_log("[SQLITE] - ", "Initialized SQLITE", -1);

    return 0;
}

int write_to_sqlite(char* topic, char* message) {
    char sql_buffer[4096];
    snprintf(sql_buffer, sizeof(sql_buffer), 
    "INSERT INTO messages (topic, message, date) VALUES ('%s', '%s', CURRENT_TIMESTAMP);", 
    topic, message); 

    char* msg;
    if (sqlite3_exec(db, sql_buffer, NULL, NULL, &msg) != SQLITE_OK) {
        create_log("[SQLITE] - ", msg, 0);
        sqlite3_free(msg);
        return -1;
    }

    return 0;
}

void cleanup_sqlite() {
    if (db != NULL) {
        sqlite3_close(db);
    }
}
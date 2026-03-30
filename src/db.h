#ifndef DB_H
#define DB_H

int init_sqlite();
int write_to_sqlite(char* topic, char* message);
void cleanup_sqlite();

#endif
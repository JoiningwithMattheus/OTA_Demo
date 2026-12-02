#ifndef SENDER_LOGGER_H
#define SENDER_LOGGER_H

void sender_logger_init(void);
void sender_log(const char *line);
void sender_local_log(const char *line);
void sender_observer_init(void);
int sender_observer_send(const char *line);

#endif

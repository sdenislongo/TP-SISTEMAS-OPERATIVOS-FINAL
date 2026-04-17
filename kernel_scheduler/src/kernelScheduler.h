#ifndef MAIN_H
#define MAIN_H

#include <utils/utils.h>
#include <pthread.h>

void* atender_cliente(void* arg);
t_log* logger;

#endif
//tcp_send.h
#ifndef TCP_SEND_H
#define TCP_SEND_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <string.h>      
#include <sys/select.h>

#include "main.h"



void read_line(const char *prompt, char *buffer, size_t size);
void send_line(int sockfd, const char *line);
int receive_response(int sockfd, char *buffer, size_t size);
void convert_input(char *input, user_t *user);
fsm_state_t tcp_start_state(int sockfd, char *input, char *buffer);
fsm_state_t tcp_auth_state(int sockfd, char *input, char *buffer, user_t user);
fsm_state_t tcp_open_state(int sockfd, char *input, char *buffer, user_t user);
fsm_state_t tcp_join_state(char *buffer);
void send_tcp(arg_t arguments);

#endif // TCP_SEND_H
//UDP_SEND.h
#ifndef UDP_SEND_H
#define UDP_SEND_H

#include <stdio.h>
#include "main.h"




bool ignore_duplicate(uint16_t msg_id, const char *msg);
bool udp_send(int sockfd, const char *data, int len, struct sockaddr_in *addr, uint16_t msg_id, arg_t *args);
bool udp_send_line(int sockfd, const char *input, user_t *user, char *buffer, struct sockaddr_in *addr, arg_t *args);
int reply_udp(char *buffer, int received_len, uint16_t *ref_id_out, const char **msg_out);
int udp_receive_response(int sockfd, char *buffer, struct sockaddr_in *addr);
int make_udp_msg(uint8_t type, const user_t *user, const char *msg, char *buffer);
fsm_state_t udp_start_state(int sockfd, char *input, char *buffer, struct sockaddr_in *addr, arg_t arguments);
fsm_state_t udp_auth_state(int sockfd, char *input, char *buffer, user_t *user, struct sockaddr_in *addr, arg_t args);
fsm_state_t udp_open_state(int sockfd, char *input, char *buffer, user_t *user, struct sockaddr_in *addr, arg_t args);
fsm_state_t udp_join_state(char *buffer);
void send_udp(arg_t arguments);


#endif // UDP_SEND_H
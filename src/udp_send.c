#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include "tcp_send.h"
#include "udp_send.h"
#include "main.h"

uint16_t current_msg_id = 1;  
uint16_t last_msg = 0;
char last_content[MAX_LINE] = "";
int last_msg_len = 0;

/** 
 * @brief  Ignores duplicate messages.
 * @param  msg_id: The message ID.
 * @param  msg: The message content.
 * @param  len: The length of the message.
 * @return true if the message is a duplicate, false otherwise.
 */
bool ignore_duplicate(uint16_t msg_id, const char *msg) {
    int len = strlen(msg);
    // Check if the message is a duplicate
    if (msg_id == last_msg && len == last_msg_len && strncmp(msg, last_content, len) == 0) {
        return true;
    }

    last_msg = msg_id;
    last_msg_len = len;
    memcpy(last_content, msg, len);
    last_content[len] = '\0';

    // Return false if the message is not a duplicate
    return false;
}

/**
 * @brief  Sends a UDP message with confitm message.
 * @param  sockfd: The socket file descriptor.
 * @param  data: The data to send.
 * @param  len: The length of the data.
 * @param  addr: The address to send the data to.
 * @param  msg_id: The message ID.
 * @param  args: The arguments structure.
 * @return true if the message was sent successfully, false otherwise.
 */
bool udp_send(int sockfd, const char *data, int len, struct sockaddr_in *addr, uint16_t msg_id, arg_t *args) {
    // Send the data
    for (int attempt = 1; attempt <= args->udp_max_numb; attempt++) {
        sendto(sockfd, data, len, 0, (struct sockaddr *)addr, sizeof(*addr));

        fd_set readfds;
        // Set timeout for receiving confirmation
        struct timeval timeout;
        timeout.tv_sec = args->udp_timeout / 1000;
        timeout.tv_usec = (args->udp_timeout % 1000) * 1000;

        FD_ZERO(&readfds);
        FD_SET(sockfd, &readfds);

        // Wait for confirmation or timeout
        if (select(sockfd + 1, &readfds, NULL, NULL, &timeout) > 0 && FD_ISSET(sockfd, &readfds)) {
            char temp_buf[MAX_LINE];
            memset(temp_buf, 0, sizeof(temp_buf));
            // Receive confirmation
            int received = recvfrom(sockfd, temp_buf, sizeof(temp_buf), 0, NULL, NULL);
            // Check if the confirmation is valid and confirm
            if (received >= 3 && temp_buf[0] == 0x00) {
                uint16_t confirm_id = (temp_buf[1] << 8) | temp_buf[2];
                // Check if the confirmation the sent message
                if (confirm_id == msg_id) {
                    return true;
                }
            }
        }
    }

    printf("ERROR: no CONFIRM\n");
    return false;
}

/**
 * @brief  Sends a line to the server using UDP.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The input line to send.
 * @param  user: The user structure.
 * @param  buffer: The buffer to store the message.
 * @param  addr: The address to send the message to.
 * @param  args: The arguments structure.
 * @return true if the message was sent successfully, false otherwise.
 */
bool udp_send_line(int sockfd, const char *input, user_t *user, char *buffer, struct sockaddr_in *addr, arg_t *args) {
    uint8_t type;
    char *msg = NULL;
    // Set the message type based on the input
    if (strncmp(input, "AUTH ", 5) == 0) {
        type = 0x02;
    }
    else if (strncmp(input, "JOIN ", 5) == 0) {
        type = 0x03;
    }
    else if (strncmp(input, "MSG FROM ", 9) == 0) {
        type = 0x04;
        msg = strstr(input, "IS ");
        if (msg) 
            msg += 3;  
    } else if (strncmp(input, "BYE FROM ", 9) == 0) {
        type = 0xFF;
    }
    else { 
        return false;
    }
    // Create the message
    int len = make_udp_msg(type, user, msg, buffer);

    uint16_t msg_id = current_msg_id - 1;

    // Check if the message was created successfully and send it
    return udp_send(sockfd, buffer, len, addr, msg_id, args);
}

/**
 * @brief  Parses the reply from the server.
 * @param  buffer: The buffer containing the server response.
 * @param  received_len: The length of the received data.
 * @param  ref_id_out: The reference ID output.
 * @param  msg_out: The message output.
 * @return The result of the reply.
 */
int reply_udp(char *buffer, int received_len, uint16_t *ref_id_out, const char **msg_out) {
    // Check if the buffer is valid
    if (received_len < 7 || buffer[0] != 0x01)
        return -1;

    int result = (uint8_t)buffer[3];
    uint16_t ref_id = (uint8_t)buffer[4] << 8 | (uint8_t)buffer[5];
    char *msg = buffer + 6;

    if (ref_id_out) 
        *ref_id_out = ref_id;
    if (msg_out) 
        *msg_out = msg;

    return result; 
}

/**
 * @brief  Receives a response from the server.
 * @param  sockfd: The socket file descriptor.
 * @param  buffer: The buffer to store the response.
 * @param  addr: The address structure to store the sender's address.
 * @return The number of bytes received, or -1 on error.
 */
int udp_receive_response(int sockfd, char *buffer, struct sockaddr_in *addr) {
    // Clear the buffer
    memset(buffer, 0, MAX_LINE);
    struct sockaddr_in send_addr;
    socklen_t addr_len = sizeof(send_addr);
    // Receive data from the server
    int received = recvfrom(sockfd, buffer, MAX_LINE - 1, 0,(struct sockaddr *)&send_addr, &addr_len);

    // Check if the received data is valid
    if (received >= 0 && received < MAX_LINE)
        buffer[received] = '\0';
    else
        buffer[MAX_LINE - 1] = '\0';

    buffer[received] = '\0';  
    memcpy(addr, &send_addr, sizeof(*addr));

    uint8_t type = (uint8_t)buffer[0];
    char confirm[3] = {0x00, buffer[1], buffer[2]};

    uint16_t msg_id = ((uint8_t)buffer[1] << 8) | (uint8_t)buffer[2];

    // Replt
    if (type == 0x01 && received >= 7) {  
        uint16_t ref_id;
        const char *msg;
        int result = reply_udp(buffer, received, &ref_id, &msg);
        sendto(sockfd, confirm, 3, 0, (struct sockaddr *)&send_addr, addr_len);
    
        if (result == 1) {
            char temp[MAX_LINE];
            int len = snprintf(temp, MAX_LINE, "REPLY OK IS %s", msg);
            memcpy(buffer, temp, len + 1);
        } else if (result == 0) {
            char temp[MAX_LINE];
            int len = snprintf(temp, MAX_LINE, "REPLY NOK IS %s", msg);
            memcpy(buffer, temp, len + 1);
        } 
        return received;
    }
    // Error
     else if (type == 0xFE && received >= 4) {  
        const char *name = buffer + 3;
        const char *msg = name + strlen(name) + 1;

        if ((name - buffer < received) && (msg - buffer < received)) {
            printf("ERROR FROM %s: %s\n", name, msg);
            char temp[MAX_LINE];
            int len = snprintf(temp, MAX_LINE, "ERR FROM %s IS %s", name, msg);
            memcpy(buffer, temp, len + 1);
        } 

        sendto(sockfd, confirm, 3, 0, (struct sockaddr *)&send_addr, addr_len);
        return received;

    }
    // Message 
    else if (type == 0x04 && received > 4) {  
        const char *disp_name = buffer + 3;
        const char *msg = disp_name + strlen(disp_name) + 1;

        if ((disp_name - buffer < received) && (msg - buffer < received)) {
            sendto(sockfd, confirm, 3, 0, (struct sockaddr *)&send_addr, addr_len);

            if (ignore_duplicate(msg_id, msg)) {
                return 0;
            }
            char temp[MAX_LINE];
            int len = snprintf(temp, MAX_LINE, "MSG FROM %s IS %s", disp_name, msg);
            memcpy(buffer, temp, len + 1);
            return received;
        }

    }
    // Bye 
    else if (type == 0xFF && received >= 4) {  
        sendto(sockfd, confirm, 3, 0, (struct sockaddr *)&send_addr, addr_len);
        memcpy(buffer, "BYE", 4);
        return received;
    }  
    // Ping
    else if (type == 0xFD && received >= 3) {  
        sendto(sockfd, confirm, 3, 0, (struct sockaddr *)&send_addr, addr_len);
        return received;

    }

    return received;
}


/**
 * @brief  Creates a UDP message.
 * @param  type: The message type.
 * @param  user: The user structure.
 * @param  msg: The message content.
 * @param  buffer: The buffer to store the message.
 * @return The length of the created message.
 */
int make_udp_msg(uint8_t type, const user_t *user, const char *msg, char *buffer) {
    int offset = 0;
    buffer[offset++] = type;
    uint16_t net_id = htons(current_msg_id++);
    memcpy(buffer + offset, &net_id, 2);
    offset += 2;
    
    switch (type) {
        // Auth
        case 0x02: { 
            memcpy(buffer + offset, user->login, strlen(user->login) + 1); 
            offset += strlen(user->login)+ 1;
            memcpy(buffer + offset, user->disp_name, strlen(user->disp_name) + 1); 
            offset += strlen(user->disp_name) + 1;
            memcpy(buffer + offset, user->password, strlen(user->password) + 1); 
            offset += strlen(user->password) + 1;
            break;
        }
        // Join
        case 0x03: { 
            memcpy(buffer + offset, user->channel, strlen(user->channel) + 1); 
            offset += strlen(user->channel) + 1;
            memcpy(buffer + offset, user->disp_name, strlen(user->disp_name) + 1);
            offset += strlen(user->disp_name) + 1;
            break;
        }
        // Message
        case 0x04: { 
            // printf("Sending message '%s'\n", user->disp_name);

            memcpy(buffer + offset, user->disp_name, strlen(user->disp_name) + 1); 
            offset += strlen(user->disp_name) + 1;
            memcpy(buffer + offset, msg, strlen(msg) + 1); 
            offset += strlen(msg) + 1;
            break;
        }
        // Bye
        case 0xFF: { 
            memcpy(buffer + offset, user->disp_name, strlen(user->disp_name) + 1); 
            offset += strlen(user->disp_name) + 1;
            break;
        }
        default:
            return -1;
    }

    return offset;
}

/**
 * @brief  Start state of the UDP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @param  addr: The address structure to store the sender's address.
 * @param  arguments: The arguments structure.
 * @return The next state of the state machine.
 */
fsm_state_t udp_start_state(int sockfd, char *input, char *buffer, struct sockaddr_in *addr, arg_t arguments) {
    // Check help flag
    if (help_flag) {
        help_flag = false;
        return STATE_START;
    }
    
    // Authenticate the user
    if (udp_send_line(sockfd, input, global_user_ptr, buffer, addr, &arguments)) {

        if (strncmp(input, "AUTH ", 5) == 0) {
            return STATE_AUTH;
        }
        else if (strncmp(input, "BYE FROM", 8) == 0)
            return STATE_BYE;
    }

    return STATE_START;
}

/**
 * @brief  Auth state of the UDP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @param  user: The user structure.
 * @param  addr: The address structure to store the sender's address.
 * @param  args: The arguments structure.
 * @return The next state of the state machine.
 */
fsm_state_t udp_auth_state(int sockfd, char *input, char *buffer, user_t *user, struct sockaddr_in *addr, arg_t args) {
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    FD_SET(sockfd, &readfds);
    int maxfd = (sockfd > STDIN_FILENO) ? sockfd : STDIN_FILENO;

    // Wait for user input or server response
    if (select(maxfd + 1, &readfds, NULL, NULL, NULL) > 0) {
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            read_line("", input, MAX_LINE);
            convert_input(input, user);
            if (input[0] == '\0') 
                return STATE_AUTH;
            if (!udp_send_line(sockfd, input, user, buffer, addr, &args)) {
                fprintf(stderr, "ERROR: Failed to send UDP line.\n");
                return STATE_BYE;
            }
            return STATE_AUTH;
        }

        // Check if the server has sent a message
        if (FD_ISSET(sockfd, &readfds)) {
            int bytes = udp_receive_response(sockfd, buffer, addr);
            if (bytes <= 0) 
                return STATE_BYE;
            if (help_flag) {
                help_flag = false;
                return STATE_AUTH;
            }
            if (strstr(buffer, "REPLY OK")) {
                is_authenticated = true;
                char message[256];
                sscanf(buffer, "REPLY OK IS %[^\r\n]", message);
                printf("Action Success: %s\n", message);
                return STATE_OPEN;
            }
            else if (strstr(buffer, "REPLY NOK")) {
                char message[256];
                sscanf(buffer, "REPLY NOK IS %[^\r\n]", message);
                printf("Action Failure: %s\n", message);
                return STATE_AUTH;
            }
            else if (strncmp(buffer, "ERR FROM ", 9) == 0) {
                print_server_error(buffer);
                return STATE_AUTH;
            }
        }
    }
    return STATE_AUTH;
}

/**
 * @brief  Open state of the UDP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @param  user: The user structure.
 * @param  addr: The address structure to store the sender's address.
 * @param  args: The arguments structure.
 * @return The next state of the state machine.
 */
fsm_state_t udp_open_state(int sockfd, char *input, char *buffer, user_t *user, struct sockaddr_in *addr, arg_t args) {
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    FD_SET(sockfd, &readfds);
    int maxfd = (sockfd > STDIN_FILENO) ? sockfd : STDIN_FILENO;

    // Wait for user input or server response
    if (select(maxfd + 1, &readfds, NULL, NULL, NULL) > 0) {
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            read_line("", input, MAX_LINE);
            convert_input(input, user);

            if (help_flag || input[0] == '\0') {
                help_flag = false;
                return STATE_OPEN;
            }
            if (!udp_send_line(sockfd, input, user, buffer, addr, &args)) {
                fprintf(stderr, "ERROR: Failed to send.\n");
                return STATE_BYE;
            }

            if (strncmp(input, "BYE  ", 4) == 0)
                return STATE_BYE;
            else if (strncmp(input, "JOIN ", 5) == 0)
                return STATE_JOIN;

            return STATE_OPEN;
        }

        // Check if the server has sent a message
        if (FD_ISSET(sockfd, &readfds)) {
            // Receive the server response
            int bytes = udp_receive_response(sockfd, buffer, addr);
            if (bytes > 0) {
                if (strncmp(buffer, "ERR FROM ", 9) == 0 || strstr(buffer, "REPLY NOK")) {
                    print_server_error(buffer);
                    return STATE_OPEN;
                } else if (strstr(buffer, "BYE")) {
                    return STATE_BYE;
                } else if (strncmp(buffer, "MSG FROM ", 9) == 0) {
                    char sender[128], message[256];
                    if (sscanf(buffer, "MSG FROM %127s IS %[^\n]", sender, message) == 2)
                        printf("%s: %s\n", sender, message);
                    else
                        printf("%s", buffer);
                } 
            }
        }
    }

    return STATE_OPEN;
}

/**
 * @brief  Join state of the UDP client.
 * @param  buffer: The buffer to store the server response.
 * @return The next state of the state machine.
 */
fsm_state_t udp_join_state(char *buffer) {
    if (strstr(buffer, "REPLY OK")) {
        char message[256];
        if (sscanf(buffer, "REPLY OK IS %[^\r\n]", message) == 1)
            printf("Action Success: %s\n", message);
        else
            printf("Action Success: OK\n");

        return STATE_OPEN;
    } 
    else if (strstr(buffer, "REPLY NOK") || strncmp(buffer, "ERR FROM ", 9) == 0) {
        print_server_error(buffer);
        return STATE_OPEN;  
    } 
    else if (strstr(buffer, "BYE")) {
        return STATE_BYE;
    }

    return STATE_OPEN;
}


/**
 * @brief  Sends a UDP message to the server.
 * @param  arguments: The arguments structure.
 */
void send_udp(arg_t arguments) {
    // Create UDP socket
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        perror("socket");
        exit(1);
    }

    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(arguments.server_port),
    };

    if (inet_pton(AF_INET, arguments.server_ip, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid IP address\n");
        exit(1);
    }

    memcpy(&udp_global_addr, &server_addr, sizeof(server_addr));
    
    fsm_chat(sockfd, 1, &server_addr, arguments);
}

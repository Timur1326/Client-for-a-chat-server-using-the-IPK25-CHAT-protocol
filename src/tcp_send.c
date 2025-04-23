#define _POSIX_C_SOURCE 200809L
#include <string.h>
#include "tcp_send.h"


/**
 * @brief  Reads a line from stdin with a prompt.
 * @param  prompt: The prompt to display.
 * @param  buffer: The buffer to store the input.
 * @param  size: The size of the buffer.
 */
void read_line(const char *prompt, char *buffer, int size) {
    printf("%s", prompt);
    if (fgets(buffer, size, stdin) != NULL) {
        buffer[strcspn(buffer, "\n")] = '\0';
    } else {
        snprintf(buffer, size, "/bye");
    }
}

/**
 * @brief  Sends a line to the server.
 * @param  sockfd: The socket file descriptor.
 * @param  line: The line to send.
 */
void send_line(int sockfd, const char *line) {
    char message[MAX_LINE];
    snprintf(message, sizeof(message), "%s\r\n", line);
    send(sockfd, message, strlen(message), 0);
}

/**
 * @brief  Receives a response from the server.
 * @param  sockfd: The socket file descriptor.
 * @param  buffer: The buffer to store the response.
 * @param  size: The size of the buffer.
 * @return The number of bytes received, or -1 on error.
 */
int tcp_receive_response(int sockfd, char *buffer, int size) {
    int total = 0;
    char ch;
    while (total < size - 1) {
        int bytes = recv(sockfd, &ch, 1, 0);
        if (bytes <= 0) {
            return -1; 
        }
        buffer[total++] = ch;

        if (total >= 2 && buffer[total - 2] == '\r' && buffer[total - 1] == '\n') {
            break; 
        }
    }
    buffer[total] = '\0'; 
    // printf("Server reply: %s", buffer);
    return (int)total;
}



/**
 * @brief  Converts user input into a command for the server.
 * @param  input: The user input.
 * @param  user: The user structure.
 */
void convert_input(char *input, user_t *user) {
    int arg_count = 0;
    
    // Check if the user is authenticated
    if (!is_authenticated) {
        if (strncmp(input, "/auth ", 6) != 0 && strncmp(input, "/help", 5) != 0) {
            fprintf(stdout, "ERROR: You must authenticate first.\n");
            input[0] = '\0'; 
            return;
        }
    }

    for (int i = 0; input[i] != '\0'; ++i) {
        if (input[i] == ' ') arg_count++;
    }

    if (is_authenticated && strncmp(input, "/auth ", 6) == 0) {
        fprintf(stdout, "ERROR: Already authenticated. Cannot /auth again.\n");
        input[0] = '\0';
        return;
    }

    // Authenticate the user
    if (strncmp(input, "/auth ", 6) == 0 && arg_count == 3) {
        char *args = input + 6;
        char *login = strtok(args, " ");
        char *password = strtok(NULL, " ");
        char *dispname = strtok(NULL, " ");
    
        if (!login || !password || !dispname) {
            fprintf(stderr, "Error: /auth {Username} {Secret} {DisplayName}\n");
            input[0] = '\0';
            return;
        }
    
        free(user->login);
        free(user->password);
        free(user->disp_name);
    
        user->login = strdup(login);
        user->password = strdup(password);
        user->disp_name = strdup(dispname);
    
        snprintf(input, MAX_LINE, "AUTH %s AS %s USING %s", user->login, user->disp_name, user->password);
    } 
    // Join a channel
    else if (strncmp(input, "/join ", 6) == 0 && arg_count == 1) {
        char *args = input + 6;
        while (*args == ' ') args++; 
    
        if (*args == '\0') {
            fprintf(stderr, "Error: /join {ChannelID}\n");
            input[0] = '\0';
            return;
        }
    
        free(user->channel);
        user->channel = strdup(args);
    
        snprintf(input, MAX_LINE, "JOIN %s AS %s", user->channel, user->disp_name);
    }
    // Rename the display name
    else if (strncmp(input, "/rename ", 8) == 0 && arg_count == 1) {
        char *args = input + 8;
        while (*args == ' ') args++; 
    
        if (*args == '\0') {
            fprintf(stderr, "Error: /rename {DisplayName}\n");
            input[0] = '\0';
            return;
        }
    
        free(user->disp_name);
        user->disp_name = strdup(args);
    
        input[0] = '\0'; 
        return;
    }
    // Help command
    else if (strncmp(input, "/help", 5) == 0 && arg_count == 0) {
        printf("Help:\n");
        help_flag = true;
        user_help();
        input[0] = '\0';

    }
    // Bye command 
    else if (strncmp(input, "/bye", 4) == 0 && arg_count == 0) {
        snprintf(input, MAX_LINE, "BYE FROM %s", user->disp_name);
        user_free(user);
    } 
    else {
        while (*input == ' ') input++; 
    
        if (*input == '\0') {
            input[0] = '\0';  
            return;
        }
    
        char message[MAX_LINE];
        snprintf(message, sizeof(message), "MSG FROM %s IS %s", user->disp_name, input);
        strncpy(input, message, MAX_LINE - 1);
        input[MAX_LINE - 1] = '\0';
    }
}




/**
 * @brief  Start state of the TCP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @return The next state of the state machine.
 */
fsm_state_t tcp_start_state(int sockfd , char *input, char *buffer) {    

    // Check help flag
    if (help_flag) {
        help_flag = false;
        return STATE_START;
    }
    // Authenticate the user
    if (strncmp(input, "AUTH ", 5) == 0) {
        send_line(sockfd, input);
        return STATE_AUTH;
    } else if (strncmp(input, "BYE FROM", 8) == 0) {
        send_line(sockfd, input);
        tcp_receive_response(sockfd, buffer, sizeof(buffer));
        return STATE_BYE;
    }  
    return STATE_START;
}

/**
 * @brief  Auth state of the TCP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @param  user: The user structure.
 * @return The next state of the state machine.
 */
fsm_state_t tcp_auth_state(int sockfd, char *input, char *buffer, user_t user) {
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    FD_SET(sockfd, &readfds);
    int maxfd = (sockfd > STDIN_FILENO) ? sockfd : STDIN_FILENO;
    
    // Wait for user input or server response
    if (select(maxfd + 1, &readfds, NULL, NULL, NULL) > 0) {
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            read_line("", input, MAX_LINE);
            convert_input(input, &user);
            if (input[0] != '\0') {
                send_line(sockfd, input);
            }
            return STATE_AUTH;
        }

        // Check if the server has sent a message
        if (FD_ISSET(sockfd, &readfds)) {
            if (tcp_receive_response(sockfd, buffer, MAX_LINE) <= 0)
                return STATE_BYE;

            if (strstr(buffer, "BYE")) {
                return STATE_BYE;
            }

            if (help_flag) {
                help_flag = false;
                return STATE_AUTH;
            }
            // Servers response
            if (strstr(buffer, "REPLY OK")) {
                is_authenticated = true;
                char message[256];
                sscanf(buffer, "REPLY OK IS %[^\r\n]", message);
                printf("Action Success: %s\n", message);

                return STATE_OPEN;
            } 
            else if (strstr(buffer, "REPLY NOK")) {
                print_server_error(buffer);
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
 * @brief  Open state of the TCP client.
 * @param  sockfd: The socket file descriptor.
 * @param  input: The user input.
 * @param  buffer: The buffer to store the server response.
 * @return The next state of the state machine.
 */
fsm_state_t tcp_open_state(int sockfd, char *input, char *buffer, user_t user) {
    fd_set readfds;
    FD_ZERO(&readfds);
    FD_SET(STDIN_FILENO, &readfds);
    FD_SET(sockfd, &readfds);
    int maxfd = (sockfd > STDIN_FILENO) ? sockfd : STDIN_FILENO;

    // Wait for user input or server response
    if (select(maxfd + 1, &readfds, NULL, NULL, NULL) > 0) {
        if (FD_ISSET(STDIN_FILENO, &readfds)) {
            read_line("", input, MAX_LINE);
            convert_input(input, &user);

            if (help_flag || input[0] == '\0') {
                help_flag = false;
                return STATE_OPEN;
            }
            if (strncmp(input, "BYE ", 4) == 0) {
                send_line(sockfd, input);
                tcp_receive_response(sockfd, buffer, MAX_LINE);
                return STATE_BYE;
            } else if (strncmp(input, "JOIN ", 5) == 0) {
                send_line(sockfd, input);
                return STATE_JOIN;
            } else {
                send_line(sockfd, input);
            }
        }

        // Check if the server has sent a message
        if (FD_ISSET(sockfd, &readfds)) {
            if (tcp_receive_response(sockfd, buffer, MAX_LINE) > 0) {
                if (strncmp(buffer, "ERR FROM ", 9) == 0 || strstr(buffer, "REPLY NOK")) {
                    print_server_error(buffer);
                    return STATE_OPEN;
                } else if (strstr(buffer, "BYE")) {
                    return STATE_BYE;
                } else if (strncmp(buffer, "MSG FROM ", 9) == 0) {
                    char sender[128], message[256];
                    if (sscanf(buffer, "MSG FROM %127s IS %[^\n]", sender, message) == 2) {
                        printf("%s: %s\n", sender, message);
                    } else {
                        printf("%s", buffer);
                    }
                } else {
                    printf("%s", buffer);
                }
            }
        }
    }

    return STATE_OPEN;
}

/**
 * @brief  Join state of the TCP client.
 * @param  buffer: The buffer to store the server response.
 * @return The next state of the state machine.
 */
fsm_state_t tcp_join_state(char *buffer) {
    if (strstr(buffer, "REPLY OK")) {
        char message[256];
        if (sscanf(buffer, "REPLY OK IS %[^\r\n]", message) == 1)
            printf("Action Success: %s\n", message);
        else
            printf("Action Success: OK\n");
        return STATE_OPEN;
    } else if (strstr(buffer, "REPLY NOK") || strncmp(buffer, "ERR FROM ", 9) == 0) {
        print_server_error(buffer);
        return STATE_BYE;
    } else if (strstr(buffer, "BYE")) {
        return STATE_BYE;
    }

    return STATE_OPEN;
}
   






/**
 * @brief  Sends a TCP message to the server.
 * @param  arguments: The structure containing server information.
 */
void send_tcp(arg_t arguments) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        perror("socket");
        exit(1);
    }
    // Set socket options
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(arguments.server_port);

    if (inet_pton(AF_INET, arguments.server_ip, &server_addr.sin_addr) <= 0) {
        fprintf(stderr, "Invalid IP address");
        exit(1);
    }

    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        exit(1);
    }

    fsm_chat(sockfd, 0 , NULL, arguments);  
}

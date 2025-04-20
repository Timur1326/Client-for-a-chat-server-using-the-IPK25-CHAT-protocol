#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include <arpa/inet.h>
#include <string.h>      
#include <netdb.h>       
#include <sys/select.h>
#include <stdbool.h>
#include <signal.h>
#include "main.h"
#define MAX_LINE 512

// global socket file descriptor
int global_sockfd = -1;
// global user pointer
user_t *global_user_ptr = NULL;
// help flag to indicate if help is requested
bool help_flag = false;
// global flag to indicate if the user is authenticated
bool is_authenticated = false;

static struct option long_options[] = {
    {"transport", required_argument, 0, 't'},
    {"server", required_argument, 0, 's'},
    {"port", required_argument, 0, 'p'},
    {0, 0, 0, 0}
};


/**
 * @brief  Signal handler for SIGINT (Ctrl+C).
 *        Sends a BYE message to the server and closes the socket.
 */
void handler(){
    if (global_sockfd == -1 || global_user_ptr == NULL) {
        exit(0);
    }

    char bye_msg[MAX_LINE];
    snprintf(bye_msg, sizeof(bye_msg), "BYE FROM %s\r\n", global_user_ptr->disp_name);

    send(global_sockfd, bye_msg, strlen(bye_msg), 0);
    shutdown(global_sockfd, SHUT_WR);  

    char buffer[128];
    recv(global_sockfd, buffer, sizeof(buffer), 0);
    close(global_sockfd);

    exit(0);
}

/**
 * @brief  Prints server error messages.
 * @param  buffer: The buffer containing the server response.
 */
void print_server_error(const char *buffer) {
    if (strncmp(buffer, "ERR FROM ", 9) == 0) {
        char from[128], message[256];
        if (sscanf(buffer, "ERR FROM %127s IS %[^\r\n]", from, message) == 2) {
            printf("ERROR FROM %s: %s\n", from, message);
        } else {
            printf("%s\n", buffer); 
        }
    } else if (strncmp(buffer, "REPLY NOK IS ", 13) == 0) {
        const char *msg = buffer + 13;
        printf("Action Failure: %s\n", msg);
    } else if (strstr(buffer, "REPLY NOK") != NULL) {
        printf("Action Failure: NOK\n");
    }
}



/**
 * @brief  Reads a line from stdin with a prompt.
 * @param  prompt: The prompt to display.
 * @param  buffer: The buffer to store the input.
 * @param  size: The size of the buffer.
 */
void read_line(const char *prompt, char *buffer, size_t size) {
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
int receive_response(int sockfd, char *buffer, size_t size) {
    size_t total = 0;
    char ch;
    while (total < size - 1) {
        ssize_t bytes = recv(sockfd, &ch, 1, 0);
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
 * @brief  Prints the help message.
 */
void print_help() {
    printf("Usage: ./ipk25chat-client -t tcp -s server_ip [-p port]\n");
}


/**
 * @brief  Displays user help information.
 */
void user_help() {
    printf("Use commands:\n");
    printf("    /auth {Username} {Secret} {DisplayName}\n");
    printf("    /join {ChannelID}\n");
    printf("    /rename {DisplayName}\n");
    printf("    /bye\n");
}

/**
 * @brief  Frees the user structure.
 * @param  user: The user structure to free.
 */
void user_free(user_t *user) {
    free(user->login);
    free(user->disp_name);
    free(user->password);
    free(user->channel);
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
    if (strncmp(input, "AUTH ", 5) == 0) {
        send_line(sockfd, input);
        return STATE_AUTH;
    } else if (strncmp(input, "BYE FROM", 8) == 0) {
        send_line(sockfd, input);
        receive_response(sockfd, buffer, sizeof(buffer));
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
            if (receive_response(sockfd, buffer, MAX_LINE) <= 0)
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

                free(user.disp_name);
                user.disp_name = strdup("c");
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
                receive_response(sockfd, buffer, MAX_LINE);
                return STATE_BYE;
            } else if (strncmp(input, "JOIN ", 5) == 0) {
                send_line(sockfd, input);
                return STATE_JOIN;
            } else {
                send_line(sockfd, input);
            }
        }


        if (FD_ISSET(sockfd, &readfds)) {
            if (receive_response(sockfd, buffer, MAX_LINE) > 0) {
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
 * @brief  Main function for the chat client.
 * @param  sockfd: The socket file descriptor.
 */
void fsm_chat(int sockfd ) {
    fsm_state_t state = STATE_START;
    char input[MAX_LINE], buffer[MAX_LINE] = {0};
    static user_t user = {0};
    global_sockfd = sockfd;
    global_user_ptr = &user;

    while (state != STATE_BYE) {
        switch (state) {
            case STATE_START: {
                read_line("", input, sizeof(input));
                convert_input(input, &user);
                state = tcp_start_state(sockfd, input, buffer);

                break;
            }
            case STATE_AUTH: {
                state = tcp_auth_state(sockfd, input, buffer, user);
                break;
            }
            case STATE_OPEN: {
                state = tcp_open_state(sockfd, input, buffer, user);
                break;
            }
            case STATE_JOIN: {
                if (receive_response(sockfd, buffer, sizeof(buffer)) > 0) {
                    state = tcp_join_state(buffer);
                }
                break;
            }
            default:
                state = STATE_BYE;
                close(sockfd); 
                break;
        }
    }
}


/**
 * @brief  Parses command line arguments.
 * @param  argc: The number of arguments.
 * @param  argv: The array of arguments.
 * @param  arguments: The structure to store the parsed arguments.
 */
void parse_arg(int argc, char *argv[], arg_t *arguments) {
    arguments->server_ip = NULL;
    arguments->server_port = 4567; 
    arguments->protocol = NULL;

    int opt;
    int option_index = 0;

    if (argc == 1 || (argc == 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0))) {
        print_help();
        exit(0);
    }

    // Parse command line arguments
    while ((opt = getopt_long(argc, argv, "t:s:p:", long_options, &option_index)) != -1) {
        switch (opt) {
            case 't':
                arguments->protocol = strdup(optarg);
                break;
            case 's':
                arguments->server_ip = strdup(optarg);
                break;
            case 'p':
                arguments->server_port = atoi(optarg);
                break;
            default:
                print_help();
                exit(1);
        }
    }
    if (!arguments->server_ip || !arguments->protocol || 
        (strcmp(arguments->protocol, "tcp") != 0 && strcmp(arguments->protocol, "udp") != 0)) {
        fprintf(stderr, "Missing or invalid arguments.\n");
        print_help();
        exit(1);
    }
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

    fsm_chat(sockfd);  
}

/**
 * @brief  Resolves a hostname to an IP address.
 * @param  host: The hostname to resolve.
 * @return The resolved IP address as a string.
 */
char *resolve_host(const char *host) {
    static char ipstr[INET6_ADDRSTRLEN];

    struct in_addr addr4;

    // Check if host is already in IPV4 format
    if (inet_pton(AF_INET, host, &addr4) == 1) {
        inet_ntop(AF_INET, &addr4, ipstr, sizeof(ipstr));
        return ipstr;
    }

    struct addrinfo hints, *res, *p;
    int status;

    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;    
    hints.ai_socktype = SOCK_STREAM; 

    // Get address info    
    if ((status = getaddrinfo(host, NULL, &hints, &res)) != 0) {
        fprintf(stderr, "Error getaddrinfo\n");
        exit(1);
    }
    
    // Loop through results and get IPV4 address
    for(p = res; p != NULL; p = p->ai_next) {
        if (p->ai_family == AF_INET) { // IPv4
            struct sockaddr_in *ipv4 = (struct sockaddr_in *)p->ai_addr;
            inet_ntop(AF_INET, &(ipv4->sin_addr), ipstr, sizeof(ipstr));
            break;
        } 
    }
    
    freeaddrinfo(res);
    return ipstr;
}



int main(int argc, char *argv[]) {
    arg_t arguments;
    // Parse command line arguments
    parse_arg(argc, argv, &arguments);
    // Set signal handler for SIGINT
    signal(SIGINT, handler);

    // Resolve server IP address
    arguments.server_ip = resolve_host(arguments.server_ip);
    // printf("Resolved server IP: %s\n", arguments.server_ip);
    // printf("Server port: %d\n", arguments.server_port);
    // printf("Protocol: %s\n", arguments.protocol);


    // Check if the protocol is TCP
    if (strcmp(arguments.protocol, "tcp") == 0) {
        // Send TCP message to the server
        send_tcp(arguments);
    } else {
        fprintf(stderr, "Unsupported protocol: %s\n", arguments.protocol);
        exit(1);
    }
   
    
    return 0;
}

#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <getopt.h>
#include <arpa/inet.h>
#include "main.h"
#include <string.h>      
#include <netdb.h>       
#include <sys/select.h>
#include <stdbool.h>

#define MAX_LINE 512

bool help_flag = false;

static struct option long_options[] = {
    {"transport", required_argument, 0, 't'},
    {"server", required_argument, 0, 's'},
    {"port", required_argument, 0, 'p'},
    {0, 0, 0, 0}
};


void read_line(const char *prompt, char *buffer, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (fgets(buffer, size, stdin) != NULL) {
        buffer[strcspn(buffer, "\n")] = '\0';
    }
}

void send_line(int sockfd, const char *line) {
    char msg[MAX_LINE];
    snprintf(msg, sizeof(msg), "%s\r\n", line);
    send(sockfd, msg, strlen(msg), 0);
}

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

void print_help() {
    printf("Usage: ./ipk25chat-client -t tcp -s server_ip [-p port]\n");
}

void user_help() {
    printf("Use commands:\n");
    printf("    /auth {Username} {Secret} {DisplayName}\n");
    printf("    /join {ChannelID}\n");
    printf("    /rename {DisplayName}\n");
    printf("    /bye\n");
}

void user_free(user_t *user) {
    free(user->login);
    free(user->disp_name);
    free(user->password);
    free(user->channel);
}




void convert_input(char *input, user_t *user) {
    int arg_count = 0;

    for (int i = 0; input[i] != '\0'; ++i) {
        if (input[i] == ' ') arg_count++;
    }

    if (strncmp(input, "/auth ", 6) == 0 && arg_count == 3) {
        char *args = input + 6;
        char login[128], dname[128], password[128];

        int res = sscanf(args, "%127s %127s %127s", login,password, dname);
        if (res != 3) {
            fprintf(stderr, "Error: /auth {Username} {Secret} {DisplayName}\n");
            input[0] = '\0';
            return;
        }

        free(user->login); free(user->disp_name); free(user->password);

        user->login = strdup(login);
        user->disp_name = strdup(dname);
        user->password = strdup(password);

        snprintf(input, MAX_LINE, "AUTH %s AS %s USING %s", user->login, user->disp_name, user->password);

    } else if (strncmp(input, "/join ", 6) == 0 && arg_count == 1) {
        char *args = input + 6;
        char channel[128];

        int res = sscanf(args, "%127s", channel);
        if (res != 1) {
            fprintf(stderr, "Error: /join {ChannelID}\n");
            input[0] = '\0';
            return;
        }

        free(user->channel);
        user->channel = strdup(channel);

        snprintf(input, MAX_LINE, "JOIN %s AS %s", user->channel, user->disp_name);

    } else if (strncmp(input, "/rename ", 8) == 0 && arg_count == 1) {
        char *args = input + 8;
        char newname[128];

        int res = sscanf(args, "%127s", newname);
        if (res != 1) {
            fprintf(stderr, "Error: /rename {DisplayName}\n");
            input[0] = '\0';
            return;
        }

        free(user->disp_name);
        user->disp_name = strdup(newname);

    } else if (strncmp(input, "/help", 5) == 0 && arg_count == 0) {
        help_flag = true;
        user_help();
        input[0] = '\0';

    } else if (strncmp(input, "/bye", 4) == 0 && arg_count == 0) {
        snprintf(input, MAX_LINE, "BYE FROM %s", user->disp_name);
        user_free(user);
    } 
    else {
        char newinput[128];

        sscanf(input, "%[^\n]", newinput);

        snprintf(input, MAX_LINE, "MSG FROM %s IS %s", user->disp_name, newinput);
    }
}


void fsm_chat(int sockfd) {
    fsm_state_t state = STATE_START;
    char input[MAX_LINE], buffer[MAX_LINE] = {0};

    while (state != STATE_BYE) {
        switch (state) {
            case STATE_START:
                // read_line("START: ", input, sizeof(input));
                read_line("", input, sizeof(input));
                
                user_t user = {0};
                convert_input(input, &user);
                // printf("Input: %s\n", input);
                if (strncmp(input, "AUTH ", 5) == 0) {
                    // printf("Input: %s\n", input);
                    send_line(sockfd, input);
                    state = STATE_AUTH;
                } else if (strncmp(input, "BYE FROM", 8) == 0) {
                    send_line(sockfd, input);
                    receive_response(sockfd, buffer, sizeof(buffer));
                    state = STATE_BYE;
                }  else if (help_flag) {
                    state = STATE_START;
                }
                break;

            case STATE_AUTH:
                if (receive_response(sockfd, buffer, sizeof(buffer)) > 0) {
                    if (strstr(buffer, "REPLY OK")) {
                        state = STATE_OPEN;
                    } else if (strstr(buffer, "REPLY NOK") || strstr(buffer, "ERR") || strstr(buffer, "BYE")) {
                        state = STATE_BYE;
                    } else {
                        read_line("AUTH again: ", input, sizeof(input));
                        convert_input(input , &user);

                        send_line(sockfd, input);
                    }
                }
                break;

            case STATE_OPEN:
                // read_line("OPEN: ", input, sizeof(input));
                read_line("", input, sizeof(input));
                convert_input(input , &user);
                printf("Input: %s\n", input);
                if (strncmp(input, "BYE FROM", 8) == 0) {
                    send_line(sockfd, input);
                    receive_response(sockfd, buffer, sizeof(buffer));
                    state = STATE_BYE;
                } else if (strncmp(input, "JOIN ", 5) == 0) {
                    send_line(sockfd, input);
                    state = STATE_JOIN;
                } else {
                    send_line(sockfd, input);
                    if (receive_response(sockfd, buffer, sizeof(buffer)) > 0) {
                        if (strstr(buffer, "ERR") || strstr(buffer, "BYE")) {
                            state = STATE_BYE;
                        } else {
                            state = STATE_OPEN; // stay
                        }
                    }
                }
                break;

            case STATE_JOIN:
                if (receive_response(sockfd, buffer, sizeof(buffer)) > 0) {
                    if (strstr(buffer, "REPLY OK")) {
                        state = STATE_OPEN;
                    } else if (strstr(buffer, "ERR") || strstr(buffer, "BYE")) {
                        state = STATE_BYE;
                    } else {
                        state = STATE_OPEN;  // even without REPLY
                    }
                }
                break;

            default:
                state = STATE_BYE;
                break;
        }
    }

    close(sockfd);
    printf("Exit.\n");
}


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

    if (!arguments->server_ip || !arguments->protocol || strcmp(arguments->protocol, "tcp") != 0) {
        fprintf(stderr, "Missing or invalid arguments.\n");
        print_help();
        exit(1);
    }
}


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
        fprintf(stderr, "Invalid IP address: %s\n", arguments.server_ip);
        exit(1);
    }

    if (connect(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect");
        exit(1);
    }

    // printf("Connected to %s:%d via TCP\n", arguments.server_ip, arguments.server_port);
    fsm_chat(sockfd);
}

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
    parse_arg(argc, argv, &arguments);

    arguments.server_ip = resolve_host(arguments.server_ip);
    // printf("Resolved server IP: %s\n", arguments.server_ip);
    // printf("Server port: %d\n", arguments.server_port);
    // printf("Protocol: %s\n", arguments.protocol);

    if (strcmp(arguments.protocol, "tcp") == 0) {
        send_tcp(arguments);
    }

    return 0;
}

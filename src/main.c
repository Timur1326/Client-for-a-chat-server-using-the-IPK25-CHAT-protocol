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
#include "tcp_send.h"
#include "udp_send.h"

int global_sockfd = -1;
user_t *global_user_ptr = NULL;
bool help_flag = false;
bool is_authenticated = false;
struct sockaddr_in udp_global_addr;


static struct option long_options[] = {
    {"transport", required_argument, 0, 't'},
    {"server", required_argument, 0, 's'},
    {"port", required_argument, 0, 'p'},
    {"udp_timeout", required_argument, 0, 'd'},
    {"udp_max_numb", required_argument, 0, 'r'},
    {"help", no_argument, 0, 'h'},
    {0, 0, 0, 0}
};


/**
 * @brief  Signal handler for SIGINT (Ctrl+C).
 *        Sends a BYE message to the server and closes the socket.
 */
void handler() {
    if (global_sockfd == -1 || global_user_ptr == NULL) {
        exit(0);
    }

    char bye_msg[MAX_LINE];
    snprintf(bye_msg, sizeof(bye_msg), "BYE FROM %s\r\n", global_user_ptr->disp_name);
    // Send the BYE message to the server
    send(global_sockfd, bye_msg, strlen(bye_msg), 0);
    // Wait for the server response
    shutdown(global_sockfd, SHUT_WR);

    char buffer[128];

    // Receive the server response
    recv(global_sockfd, buffer, sizeof(buffer), 0);
    close(global_sockfd);
    exit(0);
}

/**
 * @brief  Prints server error messages.
 * @param  buffer: The buffer containing the server response.
 */
void print_server_error(const char *buffer) {
    // Check for error messages
    if (strncmp(buffer, "ERR FROM ", 9) == 0) {
        char from[128], message[256];
        if (sscanf(buffer, "ERR FROM %127s IS %[^\r\n]", from, message) == 2) {
            printf("ERROR FROM %s: %s\n", from, message);
        } else {
            printf("%s\n", buffer); 
        }
    } 
    else if (strncmp(buffer, "REPLY NOK IS ", 13) == 0) {
        const char *msg = buffer + 13;
        printf("Action Failure: %s\n", msg);
    } 
    else if (strstr(buffer, "REPLY NOK") != NULL) {
        printf("Action Failure: NOK\n");
    }
}





/**
 * @brief  Prints the help message.
 */
void print_help() {
    printf("Usage: ./ipk25chat-client -t Transport protocol used for connection -s Server IP or hostname [-p Server port] [-d UDP confirmation timeout (in milliseconds)]  [-r Maximum number of UDP retransmissions] t\n");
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
 * @brief  Main function for the chat client.
 * @param  sockfd: The socket file descriptor.
 */
void fsm_chat(int sockfd, int is_udp, struct sockaddr_in *udp_addr , arg_t arguments) {
    fsm_state_t state = STATE_START;
    char input[MAX_LINE], buffer[MAX_LINE] = {0};
    static user_t user = {0};
    global_sockfd = sockfd;
    global_user_ptr = &user;

    // Cycle through states
    while (state != STATE_BYE) {
        switch (state) {
            case STATE_START: {
                // Read user input
                read_line("", input, sizeof(input));
                // Convert input to user structure
                convert_input(input, &user);
                if (is_udp) {
                    state = udp_start_state(sockfd, input, buffer,udp_addr, arguments);
                } else {
                    state = tcp_start_state(sockfd, input, buffer);
                }
                break;
            }
            
            case STATE_AUTH: {
                if (is_udp) {
                    state = udp_auth_state(sockfd, input, buffer, &user, udp_addr, arguments);
                } else {
                    state = tcp_auth_state(sockfd, input, buffer, user);
                }
                break;
            }

            case STATE_OPEN: {
                if (is_udp) {
                    state = udp_open_state(sockfd, input, buffer, &user, udp_addr, arguments);
                } else {
                    state = tcp_open_state(sockfd, input, buffer, user);
                }
                break;
            }

            case STATE_JOIN: {
                int recieived;
                if (is_udp) {
                    recieived = udp_receive_response(sockfd, buffer, udp_addr);
                } else {
                    recieived = tcp_receive_response(sockfd, buffer, sizeof(buffer));
                }
                if (recieived > 0) {
                    state = tcp_join_state(buffer); 
                }
                break;
            }

            default:
                state = STATE_BYE;
                
                break;
        }
    }
    close(sockfd);
    exit(0);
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
    arguments->udp_timeout = 250; 
    arguments->udp_max_numb = 3; 
    arguments->protocol = NULL;

    int opt;
    int option_index = 0;

    if (argc == 1 || (argc == 2 && (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0))) {
        print_help();
        exit(0);
    }

    // Parse command line arguments
    while ((opt = getopt_long(argc, argv, "t:s:p:d:r:", long_options, &option_index)) != -1) {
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
            case 'd': // UDP timeout
                arguments->udp_timeout = atoi(optarg);
                break;
            case 'r': // UDP max number
                arguments->udp_max_numb = atoi(optarg);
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
    // printf("UDP timeout: %d\n", arguments.udp_timeout);
    // printf("UDP max number: %d\n", arguments.udp_max_numb);


    // Check if the protocol is TCP
    if (strcmp(arguments.protocol, "tcp") == 0) {
        // Send TCP message to the server
        send_tcp(arguments);
    } else if (strcmp(arguments.protocol, "udp") == 0) {
        // Send UDP message to the server
        send_udp(arguments);
    } else {
        fprintf(stderr, "Invalid protocol: %s\n", arguments.protocol);
        print_help();
        exit(1);
    }
   
    
    return 0;
}

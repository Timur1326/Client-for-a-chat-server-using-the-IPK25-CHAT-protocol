#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <getopt.h>
#include "main.h"

void print_help() {
    printf("Usage: ./ipk25chat-client\n");
}

static struct option long_options[] = {
    {"transport", required_argument, 0, 't'},
    {"server", required_argument, 0, 's'},
    {"port", required_argument, 0, 'p'},
    {0, 0, 0, 0}
};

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
                exit(EXIT_FAILURE);
        }
    }

    if (!arguments->server_ip || !arguments->protocol) {
        fprintf(stderr, "Missing required arguments.\n");
        print_help();
        exit(1);
    }
}


int main(int argc, char *argv[]) {

    arg_t arguments;
    parse_arg(argc, argv, &arguments);

    printf("Server IP: %s\n", arguments.server_ip);
    printf("Port: %d\n", arguments.server_port);
    printf("Protocol: %s\n", arguments.protocol);

    printf("Hello, World!\n");
    return 0;
}
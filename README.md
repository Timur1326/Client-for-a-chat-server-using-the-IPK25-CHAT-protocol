# IPK Project 2: Client for a chat server using the IPK25-CHAT protocol

- Author: Timur Nurtdinov (xnurtd00)
- Date: 20.04.2025

## Introduction

This project's task is to design and implement a client application that can communicate with a remote server using the IPK25-CHAT protocol. I have only implemented the TCP variant. 

## Theory
The Transmission Control Protocol (TCP) is one of the main protocols of the Internet protocol suite. It originated in the initial network implementation in which it complemented the Internet Protocol (IP). Therefore, the entire suite is commonly referred to as TCP/IP. TCP provides reliable, ordered, and error-checked delivery of a stream of octets (bytes) between applications running on hosts communicating via an IP network. Major internet applications such as the World Wide Web, email, remote administration, and file transfer rely on TCP, which is part of the transport layer of the TCP/IP suite. 

Key features of TCP include:
- **Reliable delivery**: Ensures that data is delivered without errors and in the correct order.
- **Flow control**: Prevents the sender from overwhelming the receiver with too much data at once.
- **Congestion control**: Adjusts data transmission based on the current network capacity.


## User Manual

#### Project Assembly

To build the project, use the `make` utility. A `Makefile` is provided in the root directory.

This will produce an executable file `ipk25chat-client`.

The client application supports the following command-line parameters at launch:

| Parameter | Required | Description                             |
|-----------|----------|-----------------------------------------|
| `-t`      | Yes      | Transport protocol (must be `tcp`)      |
| `-s`      | Yes      | IP address or hostname of the server    |
| `-p`      | No       | Server port number (default: `4567`)    |
---

## Supported Client Commands

After starting the client and authenticating, the following commands can be used to interact with the server:

| Command Format                           | Description                                         |
|------------------------------------------|-----------------------------------------------------|
| `/auth <Username> <Secret> <DisplayName>` | Authenticate with the server                        |
| `/join <ChannelID>`                       | Join a specific chat channel                        |
| `/rename <DisplayName>`                  | Change the display name                             |
| `/bye`                                    | Disconnect from the server gracefully               |
| `<message>`                               | Send a message to the current channel |
| `/help`                                   | Show help message with list of available commands   |


## Implementation

The client is implemented using the **TCP** and follows a finite state machine. Below are the key components and workflow of the application:

### Argument Parsing
First the program parses the arguments that include :
- transport protocol (only TCP is supported),
- server address,
- and port (default is 4567).

### TCP Connection 
Then the connection to the server is made using TCP

### Finite State Machine
States: 
- `STATE_START`: The initial `/auth` command is expected from the user.
- `STATE_AUTH`: The client is waiting for a response from the server `Reply OK` or `Reply NOK`. If ok goes to open state , else stay here in auth.
- `STATE_OPEN`: States when a user can use the chat room : send messages , switch between the channels and respond to mistakes. 
- `STATE_JOIN`: Switching between channels goes to open state if successful.
- `STATE_BYE`: Ending the user's work with the server.

### Command Convert
User inputs are interpreted and transformed into valid protocol messages using `convert_input()`:
- `/auth login secret displayname` → `AUTH login AS displayname USING secret`
- `/join channel` → `JOIN channel AS displayname`
- `/rename newdisplayname` → Changes display name locally
- Any other message is sent as `MSG FROM displaynaeme IS message`

### Comunication From Server
The client sends and receives messages using `send()` and `recv()` functions. Each message is expected to end with `\r\n`. 


## Testing

### 1. Authentication
The first screenshot shows successful authentication the second one is incorrect

![](./images/auth.png)


![](./images/auth_error.png)

### 2. Join

This test checks the switching between channels.

![](./images/join.png)

### 3. Message 

Here you can see that the user's message is displayed correctly on the server.

![](./images/message.png)

### 4. Rename 
In this test you can see that the display nickname of the user changes correctly.

![](./images/rename.png)

![](./images/rename_dis.png)

Also, in addition to the above tests, all possible error scenarios were tested.

## Summary

Based on the above tests, we can conclude that the implemented TCP-based client works correctly in accordance with the IPK25-CHAT protocol specification. The program successfully processes:

- Authentication and restricts actions of unauthenticated users  
- Channel switching with correct processing of server responses  
- Sending messages, ensuring that they are delivered and displayed correctly  
- Changing the display name, with the change immediately reflected on the server  
- Error cases, including incorrect commands and protocol violations, with adequate display of errors  

## Bibliography:  

[RFC 793 - Transmission Control Protocol](https://datatracker.ietf.org/doc/html/rfc793)

[Wikipedia - Transmission Control Protocol](https://en.wikipedia.org/wiki/Transmission_Control_Protocol)

[TCP and UDP theory on Habr](https://habr.com/ru/articles/711578/)

[Signal Handling in C](https://stackoverflow.com/questions/2485028/signal-handling-in-c)


# IPK Project 2: Client for a chat server using the IPK25-CHAT protocol

- Author: Timur Nurtdinov (xnurtd00)
- Date: 20.04.2025

## Introduction

This project's task is to design and implement a client application that can communicate with a remote server using the IPK25-CHAT protocol. The protocol has two variants - each built on a different transport protocol(TCP/UDP).

## User Manual

#### Project Assembly

To build the project, use the `make` utility. A `Makefile` is provided in the root directory.

This will produce an executable file `ipk25chat-client`.

The client application supports the following command-line parameters at launch:

| Parameter | Required | Description                             |
|-----------|----------|-----------------------------------------|
| `-t`      | Yes      | Transport protocol     |
| `-s`      | Yes      | IP address or hostname of the server    |
| `-p`      | No       | Server port number (default: `4567`)    |
| `-d`      | No       | UDP confirmation timeout (default: `250 ms`)    |
| `-r`      | No       | Maximum number of UDP retransmissions (default: `3`)    |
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

 The chat client runs the IPK25-CHAT protocol based on **UDP** and **TCP**. 

### Argument Parsing
First the program parses the arguments that include :
- Transport protocol used for connection,
- Server IP or hostname,
- Server port (default is 4567).
- UDP confirmation timeout (in milliseconds)
- Maximum number of UDP retransmissions

### TCP Connection 

#### Finite State Machine
States: 
- `STATE_START`: The initial `/auth` command is expected from the user.
- `STATE_AUTH`: The client is waiting for a response from the server `Reply OK` or `Reply NOK`. If ok goes to open state , else stay here in auth.
- `STATE_OPEN`: States when a user can use the chat room : send messages , switch between the channels and respond to mistakes. 
- `STATE_JOIN`: Switching between channels goes to open state if successful.
- `STATE_BYE`: Ending the user's work with the server.

#### Command Convert
User inputs are interpreted and transformed into valid protocol messages using `convert_input()`:
- `/auth login secret displayname` → `AUTH login AS displayname USING secret`
- `/join channel` → `JOIN channel AS displayname`
- `/rename newdisplayname` → Changes display name locally
- Any other message is sent as `MSG FROM displaynaeme IS message`

#### Comunication From Server
The client sends and receives messages using `send()` and `recv()` functions. Each message is expected to end with `\r\n`. 

### UDP Connection 


 Unlike TCP, UDP does not establish connections. Instead, the client sends messages directly to the specified server IP and port. Since UDP does not guarantee delivery, implemented:

 - Confrmation mechanism (CONFIRM) .
 - Repeatedly send messages if there is no acknowledgement .
  
#### Finite State Machine 

 The states are the same as in TCP


 #### Confirmations 

 Each incoming message from the server (except CONFIRM) is acknowledged with a response

-  The client sends an acknowledgement for each message received
-   If no acknowledgement is received - the server can repeat the message
-   Repeats "-r" times (r is Maximum number of UDP retransmissions)
-    The client ignores duplicates

## Testing

<!-- #### 1. Authentication -->

### UDP

This example demonstrates a typical session using the UDP-based client, including authentication, channel switching, renaming, messaging, and exiting the chat.

$./ipk25chat-client -t udp -s anton5.fit.vutbr.cz

#### Authentication

##### Invalid attempt:

`/auth login secret dname` 

- Action Failure: Authentication failed - Provided user secret is not valid.

##### Valid attempt:

`/auth xnurtd00 0974f052-60af-4e98-8380-3a3ebf76cbef testname`
- Action Success: Authentication successful.
- Server: testname has joined `discord.general` via UDP.

#### Channel Switch:

`/join discord.ahoj`
- Action Success: Channel discord.ahoj successfully joined.
- Server: testname has switched from `discord.general` to `discord.ahoj`.
- Server: testname has joined `discord.ahoj` via UDP.


#### Messaging and Rename

##### Message send:

- hello it is test message

##### Rename :

- `/rename renametest`


##### Message send:
- it is rename test message


Screenshot from the discord channel proves that it works correctly

![](/IPK_Second/images/message.png)


### TCP 


The same tests were performed for the TCP version. The screenshots below show that the TCP version of the client works correctly.

![](/IPK_Second/images/terminal_tcp.png)

![](/IPK_Second/images/message_tcp.png)


Also, in addition to the above tests, all possible error scenarios were tested.

## Summary

Based on the above tests, we can conclude that the implemented TCP and UDP based client works correctly in accordance with the IPK25-CHAT protocol specification. The program successfully processes:

- Authentication and restricts actions of unauthenticated users  
- Channel switching with correct processing of server responses  
- Sending messages, ensuring that they are delivered and displayed correctly  
- Changing the display name, with the change immediately reflected on the server  
- Error cases, including incorrect commands and protocol violations, with adequate display of errors  

## Bibliography:  

- RFC 793 - Transmission Control Protocol
    - https://datatracker.ietf.org/doc/html/rfc793

- Wikipedia - Transmission Control Protocol
  - https://en.wikipedia.org/wiki/Transmission_Control_Protocol

- TCP and UDP theory on Habr
    - https://habr.com/ru/articles/711578/
    - https://habr.com/ru/companies/ruvds/articles/759988/

- Signal Handling in C
    - https://stackoverflow.com/questions/2485028/signal-handling-in-c)


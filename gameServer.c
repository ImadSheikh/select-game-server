#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>

#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>

#define BUFFER_SIZE 1024
#define MAX_GUESS 100

// ================= STRUCTURES =================

typedef struct Msg
{
    char data[BUFFER_SIZE];
    int sent;
    struct Msg *next;
} Msg;

typedef struct
{
    int fd;
    int id;

    char buffer[BUFFER_SIZE];
    int len;

    Msg *head;
    Msg *tail;
} Client;

// ================= GLOBALS =================

Client *clients;
int max_clients;
int server_fd;
int port;
int seed;

volatile sig_atomic_t stop = 0;

// ================= UTILS =================

void usage()
{
    printf("Usage: ./server <port> <seed> <max-number-of-players>\n");
    exit(1);
}

void sigint_handler(int s)
{
    (void)s;
    stop = 1;
}

void set_nonblock(int fd)
{
    int f = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, f | O_NONBLOCK);
}

// ================= MESSAGE QUEUE =================

void push(Client *c, const char *msg)
{
    Msg *m = malloc(sizeof(Msg));
    strcpy(m->data, msg);
    m->sent = 0;
    m->next = NULL;

    if (!c->head)
    {
        c->head = c->tail = m;
    }
    else
    {
        c->tail->next = m;
        c->tail = m;
    }
}

void pop(Client *c)
{
    if (!c->head)
        return;

    Msg *tmp = c->head;
    c->head = tmp->next;

    if (!c->head)
        c->tail = NULL;

    free(tmp);
}

// ================= BROADCAST =================

void broadcast(const char *msg)
{
    for (int i = 0; i < max_clients; i++)
        if (clients[i].fd > 0)
            push(&clients[i], msg);
}

void broadcast_except(const char *msg, int fd)
{
    for (int i = 0; i < max_clients; i++)
        if (clients[i].fd > 0 && clients[i].fd != fd)
            push(&clients[i], msg);
}

// ================= SERVER SETUP =================

int create_server()
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);

    int opt = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    bind(fd, (struct sockaddr *)&addr, sizeof(addr));
    listen(fd, max_clients);

    set_nonblock(fd);
    return fd;
}

// ================= CLEANUP =================

void remove_client(int i)
{
    if (clients[i].fd <= 0)
        return;

    int id = clients[i].id;
    close(clients[i].fd);

    char msg[BUFFER_SIZE];
    sprintf(msg, "Player %d disconnected\n", id);

    broadcast_except(msg, clients[i].fd);

    while (clients[i].head)
        pop(&clients[i]);

    clients[i].fd = 0;
    clients[i].id = -1;
    clients[i].len = 0;
}

// ================= GAME LOGIC =================

void handle_guess(int i, int guess, int *target)
{
    char msg[BUFFER_SIZE];
    int id = clients[i].id;

    sprintf(msg, "Player %d guessed %d\n", id, guess);
    broadcast(msg);

    if (guess < *target)
    {
        sprintf(msg, "The guess %d is too low\n", guess);
        broadcast(msg);
        return;
    }

    if (guess > *target)
    {
        sprintf(msg, "The guess %d is too high\n", guess);
        broadcast(msg);
        return;
    }

    sprintf(msg, "Player %d wins\n", id);
    broadcast(msg);

    sprintf(msg, "The correct guessing is %d\n", guess);
    broadcast(msg);

    for (int j = 0; j < max_clients; j++)
        remove_client(j);

    *target = rand() % MAX_GUESS + 1;
}

// ================= INPUT HANDLING (FIXED) =================

void handle_read(int i, int *target)
{
    char buf[BUFFER_SIZE];
    int r = recv(clients[i].fd, buf, sizeof(buf), 0);

    if (r <= 0)
    {
        remove_client(i);
        return;
    }

    for (int k = 0; k < r; k++)
    {
        char c = buf[k];

        if (clients[i].len < BUFFER_SIZE - 1)
            clients[i].buffer[clients[i].len++] = c;

        if (c == '\n')
        {

            clients[i].buffer[clients[i].len - 1] = '\0';

            char copy[BUFFER_SIZE];
            strcpy(copy, clients[i].buffer);

            clients[i].len = 0; // IMPORTANT RESET BEFORE PROCESSING

            int guess = atoi(copy);

            handle_guess(i, guess, target);
        }
    }
}

// ================= WRITE HANDLING =================

void handle_write(int i)
{
    Msg *m = clients[i].head;
    if (!m)
        return;

    int len = strlen(m->data);

    int sent = send(clients[i].fd,
                    m->data + m->sent,
                    len - m->sent,
                    0);

    if (sent <= 0)
        return;

    m->sent += sent;

    if (m->sent == len)
        pop(&clients[i]);
}

// ================= MAIN =================

int main(int argc, char **argv)
{

    if (argc != 4)
        usage();

    for (int i = 1; i < 4; i++)
        for (int j = 0; argv[i][j]; j++)
            if (argv[i][j] < '0' || argv[i][j] > '9')
                usage();

    port = atoi(argv[1]);
    seed = atoi(argv[2]);
    max_clients = atoi(argv[3]);

    if (port <= 0 || port > 65535 || max_clients <= 1)
        usage();

    srand(seed);

    clients = calloc(max_clients, sizeof(Client));

    server_fd = create_server();

    signal(SIGINT, sigint_handler);

    int target = rand() % MAX_GUESS + 1;

    fd_set r, w;

    while (!stop)
    {

        FD_ZERO(&r);
        FD_ZERO(&w);

        FD_SET(server_fd, &r);

        int maxfd = server_fd;

        for (int i = 0; i < max_clients; i++)
        {

            if (clients[i].fd > 0)
            {

                FD_SET(clients[i].fd, &r);

                if (clients[i].head)
                    FD_SET(clients[i].fd, &w);

                if (clients[i].fd > maxfd)
                    maxfd = clients[i].fd;
            }
        }

        select(maxfd + 1, &r, &w, NULL, NULL);

        if (FD_ISSET(server_fd, &r))
        {

            printf("Server is ready to read from welcome socket %d\n", server_fd);

            int fd = accept(server_fd, NULL, NULL);
            if (fd > 0)
            {

                set_nonblock(fd);

                for (int i = 0; i < max_clients; i++)
                {

                    if (clients[i].fd == 0)
                    {

                        clients[i].fd = fd;
                        clients[i].id = i + 1;

                        char msg[BUFFER_SIZE];

                        sprintf(msg,
                                "Welcome to the game, your id is %d\n",
                                clients[i].id);

                        push(&clients[i], msg);

                        sprintf(msg,
                                "Player %d joined the game\n",
                                clients[i].id);

                        broadcast_except(msg, fd);
                        break;
                    }
                }
            }
        }

        for (int i = 0; i < max_clients; i++)
        {

            if (clients[i].fd > 0 && FD_ISSET(clients[i].fd, &r))
            {
                printf("Server is ready to read from player %d on socket %d\n",
                       clients[i].id, clients[i].fd);

                handle_read(i, &target);
            }

            if (clients[i].fd > 0 && FD_ISSET(clients[i].fd, &w))
            {
                printf("Server is ready to write to player %d on socket %d\n",
                       clients[i].id, clients[i].fd);

                handle_write(i);
            }
        }
    }

    for (int i = 0; i < max_clients; i++)
        if (clients[i].fd > 0)
            close(clients[i].fd);

    close(server_fd);
    free(clients);

    return 0;
}
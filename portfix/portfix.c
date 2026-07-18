/*
 * portfix.c — LD_PRELOAD shim that forces ephemeral (port-0) UDP binds to a
 * fixed port. Used to make SampVoice's auto-assigned voice UDP socket bind
 * to a known port (matching Pterodactyl's allocated "Voice Port"), without
 * touching SampVoice's own binary at all.
 *
 * Only intercepts AF_INET + SOCK_DGRAM binds where the caller requested
 * port 0 ("any port", the standard "let the OS pick" convention). Binds
 * that already specify a real port (e.g. the game server's own UDP socket
 * on the configured game port) pass through untouched.
 *
 * Configure the target port via the PORTFIX_PORT environment variable
 * (decimal, host byte order). Defaults to 7778 if unset.
 */

#define _GNU_SOURCE
#include <dlfcn.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

typedef int (*bind_fn_t)(int, const struct sockaddr *, socklen_t);

static bind_fn_t real_bind = NULL;
static unsigned short target_port = 0;

static void portfix_init(void)
{
    if (!real_bind)
        real_bind = (bind_fn_t)dlsym(RTLD_NEXT, "bind");

    if (!target_port)
    {
        const char *env = getenv("PORTFIX_PORT");
        target_port = env ? (unsigned short)atoi(env) : 7778;
    }
}

int bind(int sockfd, const struct sockaddr *addr, socklen_t addrlen)
{
    portfix_init();

    if (addr->sa_family == AF_INET && addrlen >= sizeof(struct sockaddr_in))
    {
        struct sockaddr_in patched;
        memcpy(&patched, addr, sizeof(patched));

        if (patched.sin_port == 0)
        {
            patched.sin_port = htons(target_port);
            return real_bind(sockfd, (const struct sockaddr *)&patched, sizeof(patched));
        }
    }

    return real_bind(sockfd, addr, addrlen);
}

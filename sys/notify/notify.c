/* sys/notify/notify.c: USR1 to sway-status, and an HTTP POST to audio-hud
** that nothing waits on. sys/notify/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/notify/notify.h"
#include "sys/exec/exec.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define NOTIFY_HUD_PORT 7787
#define NOTIFY_WAIT_MS 100
#define NOTIFY_REQUEST_CAP 512

void	notify_bar(void)
{
	const char	*argv[] = {"pkill", "-USR1", "-x", "sway-status", NULL};
	int			status;

	exec_run(argv, &status);
}

void	notify_hud(bool is_visible, const char *output)
{
	char				path[160];
	char				request[NOTIFY_REQUEST_CAP];
	char				record[200];
	struct sockaddr_in	addr;
	size_t				i;
	int					fd;
	int					n;

	/* 1. the request; output names are letters, digits and dashes, but
	** anything else is %-encoded all the same */
	n = snprintf(path, sizeof(path), "/vis?grid=%d&s=", is_visible ? 1 : 0);
	for (i = 0; output[i] != '\0' && n + 4 < (int)sizeof(path); i++)
	{
		unsigned char	c;

		c = (unsigned char)output[i];
		if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
			|| (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.')
			path[n++] = (char)c;
		else
			n += snprintf(path + n, sizeof(path) - (size_t)n, "%%%02X", c);
	}
	path[n] = '\0';
	snprintf(record, sizeof(record), "hud: POST %s", path);
	if (exec_record(record))
		return ;
	n = snprintf(request, sizeof(request), "POST %s HTTP/1.1\r\n"
			"Host: 127.0.0.1:%d\r\nContent-Length: 0\r\n"
			"Connection: close\r\n\r\n", path, NOTIFY_HUD_PORT);
	/* 2. connect without blocking, send, and don't wait for an answer */
	fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (fd < 0)
		return ;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(NOTIFY_HUD_PORT);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0)
	{
		struct pollfd	pfd;
		int				soerr;
		socklen_t		len;

		pfd.fd = fd;
		pfd.events = POLLOUT;
		len = sizeof(soerr);
		soerr = 1;
		if (errno != EINPROGRESS || poll(&pfd, 1, NOTIFY_WAIT_MS) <= 0
			|| getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &len) != 0
			|| soerr != 0)
		{
			close(fd);
			return ;
		}
	}
	if (send(fd, request, (size_t)n, MSG_NOSIGNAL) != n)
		n = 0;
	close(fd);
}

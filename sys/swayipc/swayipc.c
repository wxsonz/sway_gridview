/* sys/swayipc/swayipc.c: the i3-ipc wire format ("i3-ipc", length, type,
** payload) over $SWAYSOCK. sys/swayipc/CONTRACT.md */
#define _GNU_SOURCE
#include "sys/swayipc/swayipc.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

#define SWAYIPC_MAGIC "i3-ipc"
#define SWAYIPC_MAGIC_LEN 6
#define SWAYIPC_HEADER_LEN 14
#define SWAYIPC_TIMEOUT_S 2

static int		connect_sway(void);
static t_err	send_all(int fd, const void *data, size_t len);
static t_err	read_all(int fd, void *data, size_t len);

t_err	swayipc_request(uint32_t type, const char *payload, t_reply *reply)
{
	t_err	err;
	int		fd;

	err = swayipc_connect(&fd);
	if (err == ERR_OK)
		err = swayipc_send(fd, type, payload);
	if (err != ERR_OK)
		return (err);
	return (swayipc_receive(fd, reply));
}

/* a connection, for one request */
t_err	swayipc_connect(int *fd)
{
	*fd = connect_sway();
	if (*fd < 0)
		return (ERR_NO_SWAY);
	return (ERR_OK);
}

/* the request on its way, its reply left to read on fd; on an error fd is
** closed and there is nothing to read */
t_err	swayipc_send(int fd, uint32_t type, const char *payload)
{
	char		header[SWAYIPC_HEADER_LEN];
	uint32_t	len;
	t_err		err;

	len = (uint32_t)strlen(payload);
	memcpy(header, SWAYIPC_MAGIC, SWAYIPC_MAGIC_LEN);
	memcpy(header + 6, &len, 4);
	memcpy(header + 10, &type, 4);
	err = send_all(fd, header, sizeof(header));
	if (err == ERR_OK)
		err = send_all(fd, payload, len);
	if (err != ERR_OK)
		close(fd);
	return (err);
}

/* the reply to swayipc_send's request; fd is closed */
t_err	swayipc_receive(int fd, t_reply *reply)
{
	char		header[SWAYIPC_HEADER_LEN];
	uint32_t	len;
	t_err		err;

	/* 1. the reply's header, then its body */
	err = read_all(fd, header, sizeof(header));
	if (err == ERR_OK && memcmp(header, SWAYIPC_MAGIC, SWAYIPC_MAGIC_LEN) != 0)
		err = ERR_IO;
	if (err == ERR_OK)
	{
		memcpy(&len, header + 6, 4);
		reply->len = len;
		if (len + 1 > reply->cap)
		{
			char	drop[4096];

			/* read it all, so sway isn't left writing to a dead socket */
			while (len > 0 && err == ERR_OK)
			{
				size_t	n;

				n = len < sizeof(drop) ? len : sizeof(drop);
				err = read_all(fd, drop, n);
				len -= (uint32_t)n;
			}
			if (err == ERR_OK)
				err = ERR_NO_SPACE;
		}
		else
			err = read_all(fd, reply->text, len);
	}
	close(fd);
	if (err == ERR_OK)
		reply->text[reply->len] = '\0';
	return (err);
}

static int	connect_sway(void)
{
	struct sockaddr_un	addr;
	struct timeval		timeout;
	const char			*path;
	int					fd;

	path = getenv("SWAYSOCK");
	if (path == NULL || strlen(path) >= sizeof(addr.sun_path))
		return (-1);
	fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return (-1);
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strcpy(addr.sun_path, path);
	timeout.tv_sec = SWAYIPC_TIMEOUT_S;
	timeout.tv_usec = 0;
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
	if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0)
	{
		close(fd);
		return (-1);
	}
	return (fd);
}

static t_err	send_all(int fd, const void *data, size_t len)
{
	size_t	done;

	done = 0;
	while (done < len)
	{
		ssize_t	n;

		n = send(fd, (const char *)data + done, len - done, MSG_NOSIGNAL);
		if (n < 0 && errno == EINTR)
			continue ;
		if (n <= 0)
			return (ERR_IO);
		done += (size_t)n;
	}
	return (ERR_OK);
}

static t_err	read_all(int fd, void *data, size_t len)
{
	size_t	done;

	done = 0;
	while (done < len)
	{
		ssize_t	n;

		n = read(fd, (char *)data + done, len - done);
		if (n < 0 && errno == EINTR)
			continue ;
		if (n <= 0)
			return (ERR_IO);
		done += (size_t)n;
	}
	return (ERR_OK);
}

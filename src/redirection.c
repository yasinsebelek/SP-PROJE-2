#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include "redirection.h"


int handle_redirection(char **argv)
{
int i = 0;
while (argv[i] != NULL)
{
int target_fd;
int flags;
int fd;
if (strcmp(argv[i], "<") == 0)
{
target_fd = STDIN_FILENO;
flags = O_RDONLY;
}
else if (strcmp(argv[i], ">") == 0)
{
target_fd = STDOUT_FILENO;
flags = O_WRONLY | O_CREAT | O_TRUNC;
}
else if (strcmp(argv[i], ">>") == 0)
{
target_fd = STDOUT_FILENO;
flags = O_WRONLY | O_CREAT | O_APPEND;
}
else
{
i++;
continue;
}
if (argv[i + 1] == NULL)
{
fprintf(stderr, "minishell: expected filename after redirection\n");
return -1;
}
fd = open(argv[i + 1], flags, 0644);
if (fd == -1)
{
perror("open");
return -1;
}
if (dup2(fd, target_fd) == -1)
{
perror("dup2");
close(fd);
return -1;
}
close(fd);
int j = i;
while (argv[j + 2] != NULL)
{
argv[j] = argv[j + 2];
j++;
}
argv[j] = NULL;
}
return 1;
}
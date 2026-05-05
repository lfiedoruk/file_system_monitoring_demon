#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <syslog.h>
#include <string.h>
 
int main(void) {
    pid_t pid, sid;
 
    /* Fork off the parent process */
    pid = fork();
    if (pid < 0) {
        exit(EXIT_FAILURE);
    }
 
    /* Parent exits, child continues */
    if (pid > 0) {
        exit(EXIT_SUCCESS);
    }
 
    /* Change the file mode mask */
    umask(0);
 
    /* Open syslog */
    openlog("mydaemon", LOG_PID | LOG_CONS, LOG_DAEMON);
    syslog(LOG_INFO, "Demon uruchomiony");
 
    /* Create a new SID for the child process */
    sid = setsid();
    if (sid < 0) {
        syslog(LOG_ERR, "setsid() nie powiodlo sie");
        exit(EXIT_FAILURE);
    }
 
    /* Change the current working directory to root */
    if ((chdir("/")) < 0) {
        syslog(LOG_ERR, "chdir() nie powiodlo sie");
        exit(EXIT_FAILURE);
    }
 
    /* Close standard file descriptors */
    close(STDIN_FILENO);
    close(STDOUT_FILENO);
    close(STDERR_FILENO);
 
    /* The Big Loop */
    while (1) {
        /* Daemon-specific work goes here */
        syslog(LOG_INFO, "Demon dziala...");
 
        sleep(15);
    }
 
    closelog();
    exit(EXIT_SUCCESS);
}
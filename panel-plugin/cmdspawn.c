/*
 *  Generic Monitor plugin for the Xfce4 panel
 *  Spawn - Spawn a process and capture its output
 *  Copyright (c) 2004 Roger Seguin <roger_seguin@msn.com>
 *                                  <http://rmlx.dyndns.org>
 *  Copyright (c) 2006 Julien Devemy <jujucece@gmail.com>
 *  Copyright (c) 2012 John Lindgren <john.lindgren@aol.com>
 *
 *  This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Lesser General Public
 *  License as published by the Free Software Foundation; either
 *  version 2.1 of the License, or (at your option) any later version.

 *  This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Lesser General Public License for more details.

 *  You should have received a copy of the GNU Lesser General Public
 *  License along with this library; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/* Posix-compliance to make sure that only the calling thread is
   duplicated, not the whole process (e.g Solaris) */

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 199506L
#endif

#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 500
#endif

#include "cmdspawn.h"

#include <errno.h>
#include <fcntl.h>
#include <libxfce4ui/libxfce4ui.h>
#include <memory.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/wait.h>
#include <unistd.h>

/**********************************************************************/
static gboolean
ReadChunk (int fd, GString *buf)
/**********************************************************************/
/* Append whatever is available on fd to buf */
/* Return FALSE on end-of-file or error */
{
    char chunk[4096];
    ssize_t n;

    do
        n = read (fd, chunk, sizeof (chunk));
    while (n == -1 && errno == EINTR);

    if (n <= 0)
        return FALSE;

    g_string_append_len (buf, chunk, n);
    return TRUE;
} // ReadChunk()

/**********************************************************************/
static void
SetExecError (GError **error, const char *cmd, int err)
/**********************************************************************/
/* Report that command and child's errno that could not be executed */
{
    GSpawnError code;

    switch (err)
    {
        case ENOENT:
            code = G_SPAWN_ERROR_NOENT;
            break;
        case EACCES:
            code = G_SPAWN_ERROR_ACCES;
            break;
        case ENOEXEC:
            code = G_SPAWN_ERROR_NOEXEC;
            break;
        case ENOTDIR:
            code = G_SPAWN_ERROR_NOTDIR;
            break;
        case ENOMEM:
            code = G_SPAWN_ERROR_NOMEM;
            break;
        default:
            code = G_SPAWN_ERROR_FAILED;
            break;
    }
    g_set_error (error, G_SPAWN_ERROR, code,
                 _("Failed to execute child process \"%s\" (%s)"), cmd, g_strerror (err));
} // SetExecError()

/**********************************************************************/
static void
ClosePipes (int p[2][2])
/**********************************************************************/
/* Close both ends of the stdout and stderr pipes (error paths) */
{
    close (p[0][0]);
    close (p[0][1]);
    close (p[1][0]);
    close (p[1][1]);
} // ClosePipes()


/**********************************************************************/
static void
ReportErrno (int fd)
/**********************************************************************/
/* Child: send errno to the parent through the exec-status pipe */
{
    int err = errno;
    ssize_t n;

    do
        n = write (fd, &err, sizeof (err));
    while (n == -1 && errno == EINTR);
} // ReportErrno()



/**********************************************************************/
char *
genmon_Spawn (char **argv, int *wait_status, GError **error)
/**********************************************************************/
/* Spawn a command, wait for it and capture its output from stdout or stderr */
/* Return allocated string on success, otherwise NULL */
/* NULL with error set: the command could not be run or waited for */
/* NULL with error unset: the command printed nothing */
/* wait_status (may be NULL) receives the waitpid() status once reaped */
{
    enum
    {
        OUT,
        ERR,
        OUT_ERR
    };
    enum
    {
        RD,
        WR,
        RD_WR
    };

    int aaiPipe[OUT_ERR][RD_WR];
    int aiExec[RD_WR]; /* the child reports a failed exec through it */
    int iExecErr;
    ssize_t n;
    pid_t pid;
    struct pollfd aoPoll[OUT_ERR];
    GString *aoBuf[OUT_ERR];
    int nOpen;
    int i, j, k;
    size_t len;
    char *str = NULL;

    if (!(*argv))
    {
        g_set_error_literal (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED, g_strerror (EINVAL));
        fprintf (stderr, "Spawn() error: No parameters passed!\n");
        return (NULL);
    }
    for (i = 0; i < OUT_ERR; i++)
    {
        if (pipe (aaiPipe[i]) == -1)
        {
            g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                         _("Failed to create pipe for communicating with child process (%s)"),
                         g_strerror (errno));
            perror ("pipe()");
            for (j = 0; j < i; j++)
            {
                close (aaiPipe[j][WR]); /* close write end of pipes in parent */
                close (aaiPipe[j][RD]); /* Close read end of pipes */
            }
            return NULL;
        }
    }
    /* Close-on-exec: a successful exec closes the write end, so the parent
       reads end-of-file; a failed one sends errno first */
    k = pipe (aiExec);
    if (k == 0
        && (fcntl (aiExec[RD], F_SETFD, FD_CLOEXEC) == -1
            || fcntl (aiExec[WR], F_SETFD, FD_CLOEXEC) == -1))
    {
        int err = errno;

        close (aiExec[RD]);
        close (aiExec[WR]);
        errno = err;
        k = -1;
    }
    if (k == -1)
    {
        g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                     _("Failed to create pipe for communicating with child process (%s)"),
                     g_strerror (errno));
        perror ("pipe()");
        ClosePipes (aaiPipe);
        return NULL;
    }

    switch (pid = fork ())
    {
        case -1:
            g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FORK,
                         _("Failed to fork (%s)"), g_strerror (errno));
            perror ("fork()");
            ClosePipes (aaiPipe);
            close (aiExec[RD]);
            close (aiExec[WR]);
            return (NULL);
        case 0:
            /* Redirect stdout/stderr to associated pipe's write-ends */
            for (i = 0; i < OUT_ERR; i++)
            {
                j = i + 1; // stdout/stderr file descriptor
                k = dup2 (aaiPipe[i][WR], j);
                if (k != j)
                {
                    ReportErrno (aiExec[WR]);
                    _exit (127);
                }
            }
            /* Don't leak the pipe descriptors to the command or to
               potential long-lived grandchildren. */
            for (i = 0; i < OUT_ERR; i++)
                for (j = 0; j < RD_WR; j++)
                    if (aaiPipe[i][j] > STDERR_FILENO)
                        close (aaiPipe[i][j]);
            
            /* Execute the given command */
            execvp (argv[0], argv);
            ReportErrno (aiExec[WR]);
            _exit (127);
    }

    for (i = 0; i < OUT_ERR; i++)
        close (aaiPipe[i][WR]); /* close write end of pipes in parent */

    /* If exec succeeds, return as soon as it has so to not block on the
       output pipes */
    close (aiExec[WR]);
    do
        n = read (aiExec[RD], &iExecErr, sizeof (iExecErr));
    while (n == -1 && errno == EINTR);
    close (aiExec[RD]);
    if (n == sizeof (iExecErr))
        SetExecError (error, argv[0], iExecErr);

    /* Drain both pipes until EOF *before* reaping the child */
    for (i = 0; i < OUT_ERR; i++)
    {
        aoBuf[i] = g_string_new (NULL);
        aoPoll[i].fd = aaiPipe[i][RD];
        aoPoll[i].events = POLLIN;
    }
    nOpen = OUT_ERR;
    while (nOpen > 0)
    {
        if (poll (aoPoll, OUT_ERR, -1) == -1)
        {
            if (errno == EINTR)
                continue;
            g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_READ,
                         _("Failed to read from child pipe (%s)"), g_strerror (errno));
            perror ("poll()");
            break;
        }
        for (i = 0; i < OUT_ERR; i++)
        {
            if (aoPoll[i].fd < 0 || aoPoll[i].revents == 0)
                continue;
            if (!ReadChunk (aoPoll[i].fd, aoBuf[i]))
            {
                aoPoll[i].fd = -1; /* ignored by poll() from now on */
                nOpen--;
            }
        }
    }
    /* Close read end of pipes. Done before waiting so that, if reading
       stopped early, a child still writing gets EPIPE instead of blocking */
    for (i = 0; i < OUT_ERR; i++)
        close (aaiPipe[i][RD]);

    /* Wait for child completion */
    while (waitpid (pid, wait_status, 0) == -1)
    {
        if (errno == EINTR)
            continue;
        if (error && !*error)
            g_set_error (error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                         _("Unexpected error in waitpid() (%s)"), g_strerror (errno));
        perror ("waitpid()");
        break;
    }

    /* Prefer stdout; fall back to stderr; NULL if both are empty or on error */
    for (i = 0; i < OUT_ERR; i++)
        if (aoBuf[i]->len > 0)
            break;
    if (i < OUT_ERR && !(error && *error))
    {
        /* Remove trailing carriage return if any */
        len = aoBuf[i]->len;
        if (aoBuf[i]->str[len - 1] == '\n')
            g_string_truncate (aoBuf[i], len - 1);
        str = g_string_free (aoBuf[i], FALSE);
        aoBuf[i] = NULL;
    }
    for (i = 0; i < OUT_ERR; i++)
        if (aoBuf[i])
            g_string_free (aoBuf[i], TRUE);

    return (str);
} // Spawn()


/**********************************************************************/
char *
genmon_SpawnCmd (const char *p_pcCmdLine, int *wait_status, GError **error)
/**********************************************************************/
/* Parse a command line, spawn the command, and capture its output from stdout or stderr */
/* Return allocated string on success, otherwise NULL */
{
    char **argv;
    int argc;
    GError *parse_error = NULL;
    char *str;

    /* Split the commandline into an argv array */
    if (!g_shell_parse_argv (p_pcCmdLine, &argc, &argv, &parse_error))
    {
        char *first = g_strdup_printf (_("Error in command \"%s\""), p_pcCmdLine);

        xfce_message_dialog (NULL, _("Xfce Panel"),
                             "dialog-error", first, parse_error->message,
                             "gtk-close", GTK_RESPONSE_OK, NULL);

        g_propagate_error (error, parse_error);
        g_free (first);
        return (NULL);
    }

    /* Spawn the command and free allocated memory */
    str = genmon_Spawn (argv, wait_status, error);
    g_strfreev (argv);

    return (str);
} // SpawnCmd()

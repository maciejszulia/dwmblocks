#include<errno.h>
#include<stdlib.h>
#include<stdio.h>
#include<string.h>
#include<time.h>
#include<unistd.h>
#include<signal.h>
#ifndef NO_X
#include<X11/Xlib.h>
#endif
#ifdef __OpenBSD__
#define SIGPLUS			SIGUSR1+1
#define SIGMINUS		SIGUSR1-1
#else
#define SIGPLUS			SIGRTMIN
#define SIGMINUS		SIGRTMIN
#endif
#define LENGTH(X)               (sizeof(X) / sizeof (X[0]))
#define CMDLENGTH		256
#define MIN( a, b ) ( ( a < b) ? a : b )
#define STATUSLENGTH (LENGTH(blocks) * CMDLENGTH + 1)
/* limits checked by -t: the clock needs every block done within one second, and
 * dwm keeps the status in stext[512] */
#define TICKMS			1000
#define DWMSTATUS		511

typedef struct {
	char* icon;
	char* command;
	unsigned int interval;
	unsigned int signal;
} Block;
#ifndef __OpenBSD__
void dummysighandler(int num);
#endif
void getcmds(time_t last, time_t now);
void getsigcmds(unsigned int signal);
void setupsignals();
void sighandler(int signum, siginfo_t *si, void *ucontext);
int getstatus(char *str, char *last);
void statusloop();
void termhandler(int signum);
void pstdout();
#ifndef NO_X
void setroot();
static void (*writestatus) () = setroot;
static int setupX();
static Display *dpy;
static int screen;
static Window root;
#else
static void (*writestatus) () = pstdout;
#endif


#include "blocks.h"

static char statusbar[LENGTH(blocks)][CMDLENGTH] = {0};
static char statusstr[2][STATUSLENGTH];
static int statusContinue = 1;
/* every real time signal the blocks use; empty where they do not exist */
static sigset_t rtmask;
static int returnStatus = 0;

//opens process *cmd and stores output in *output; returns 1 if the line did not fit and was cut
int getcmd(const Block *block, char *output)
{
	//make sure status is same until output is ready
	char tempstatus[CMDLENGTH] = {0};
	int signalLen = block->signal ? 1 : 0;
	//a block without a command is the bar split marker, not a process
	if (!block->command) {
		strcpy(output, "\037");
		return 0;
	}
	if (block->signal)
		tempstatus[0] = block->signal;
	strcpy(tempstatus+signalLen, block->icon);
	FILE *cmdf = popen(block->command, "r");
	if (!cmdf)
		return 0;
	int c, cut = 0;
	int i = signalLen + strlen(block->icon);
	fgets(tempstatus+i, CMDLENGTH-i-delimLen-signalLen, cmdf);
	i = strlen(tempstatus);
	if (i && tempstatus[i-1] != '\n')
		cut = (c = fgetc(cmdf)) != EOF && c != '\n';
	//if block and command output are both not empty
	if (i != signalLen) {
		//only chop off newline if one is present at the end
		i = tempstatus[i-1] == '\n' ? i-1 : i;
		if (block->signal)
			tempstatus[i++] = block->signal;
		if (delim[0] != '\0') {
			strncpy(tempstatus+i, delim, delimLen);
		}
		else
			tempstatus[i++] = '\0';
	}
	else
		tempstatus[0] = '\0';
	strcpy(output, tempstatus);
	pclose(cmdf);
	return cut;
}

/* a block refreshes when the clock crosses a multiple of its interval, so that blocks which change
 * on those boundaries are never shown late; the first run (last < 0) refreshes every block */
int due(unsigned int interval, time_t last, time_t now)
{
	return last < 0 || (interval && now / interval != last / interval);
}

void getcmds(time_t last, time_t now)
{
	const Block* current;
	for (unsigned int i = 0; i < LENGTH(blocks); i++) {
		current = blocks + i;
		if (due(current->interval, last, now))
			getcmd(current,statusbar[i]);
	}
}

void getsigcmds(unsigned int signal)
{
	const Block *current;
	for (unsigned int i = 0; i < LENGTH(blocks); i++) {
		current = blocks + i;
		if (current->signal == signal)
			getcmd(current,statusbar[i]);
	}
}

void setupsignals()
{
	struct sigaction sa = { .sa_sigaction = sighandler, .sa_flags = SA_SIGINFO };
	sigemptyset(&rtmask);
#ifndef __OpenBSD__
	    /* initialize all real time signals with dummy handler */
	for (int i = SIGRTMIN; i <= SIGRTMAX; i++) {
		signal(i, dummysighandler);
		sigaddset(&rtmask, i);
	}
#endif
	sa.sa_mask = rtmask;

	for (unsigned int i = 0; i < LENGTH(blocks); i++) {
		if (blocks[i].signal > 0)
			sigaction(SIGMINUS+blocks[i].signal, &sa, NULL);
	}

}

int getstatus(char *str, char *last)
{
	strcpy(last, str);
	str[0] = '\0';
	for (unsigned int i = 0; i < LENGTH(blocks); i++)
		strcat(str, statusbar[i]);
	if (strlen(str) >= strlen(delim))//every block may be empty
		str[strlen(str)-strlen(delim)] = '\0';
	return strcmp(str, last);//0 if they are the same
}

#ifndef NO_X
void setroot()
{
	if (!getstatus(statusstr[0], statusstr[1]))//Only set root if text has changed.
		return;
	XStoreName(dpy, root, statusstr[0]);
	XFlush(dpy);
}

int setupX()
{
	dpy = XOpenDisplay(NULL);
	if (!dpy) {
		fprintf(stderr, "dwmblocks: Failed to open display\n");
		return 0;
	}
	screen = DefaultScreen(dpy);
	root = RootWindow(dpy, screen);
	return 1;
}
#endif

void pstdout()
{
	if (!getstatus(statusstr[0], statusstr[1]))//Only write out if text has changed.
		return;
	printf("%s\n",statusstr[0]);
	fflush(stdout);
}


void statusloop()
{
	struct timespec ts;

	setupsignals();
	time_t last = -1;
	while (1) {
		/* sighandler writes the same buffers, so keep it out of the rebuild */
		sigprocmask(SIG_BLOCK, &rtmask, NULL);
		clock_gettime(CLOCK_REALTIME, &ts);
		getcmds(last, ts.tv_sec);
		last = ts.tv_sec;
		writestatus();
		sigprocmask(SIG_UNBLOCK, &rtmask, NULL);
		if (!statusContinue)
			break;
		/* wake on the next full second, or the clock on the bar skips one every ~14 s
		 * (1 s of sleep plus the work); a click must not cut the tick short either */
		clock_gettime(CLOCK_REALTIME, &ts);
		ts.tv_sec++;
		ts.tv_nsec = 0;
		while (statusContinue && clock_nanosleep(CLOCK_REALTIME, TIMER_ABSTIME, &ts, NULL) == EINTR)
			;
	}
}

/* -t: run every block once, without X and without a click, and print its time and bytes */
int testblocks()
{
	struct timespec a, b;
	double ms, sum = 0;
	int cut, cuts = 0, bytes, fail = 0;
	const struct { char *label; int got, want; } rule[] = {
		{"interval 30, 29 -> 30 s: refresh", due(30, 29, 30), 1},
		{"interval 30, 30 -> 31 s: no refresh", due(30, 30, 31), 0},
		{"interval 30, 58 -> 61 s: refresh after a skipped boundary", due(30, 58, 61), 1},
		{"interval 0, first run: refresh", due(0, -1, 61), 1},
	};

	unsetenv("BUTTON");
	for (unsigned int i = 0; i < LENGTH(blocks); i++) {
		clock_gettime(CLOCK_MONOTONIC, &a);
		cut = getcmd(blocks + i, statusbar[i]);
		clock_gettime(CLOCK_MONOTONIC, &b);
		ms = (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
		sum += ms;
		cuts += cut;
		printf("%5.0f ms %4zu B %s ", ms, strlen(statusbar[i]), cut ? "CUT" : "   ");
		for (char *p = statusbar[i]; *p; p++)
			if ((unsigned char)*p >= ' ')
				putchar(*p);
		putchar('\n');
	}
	getstatus(statusstr[0], statusstr[1]);
	bytes = strlen(statusstr[0]);
	printf("%s time: %.0f ms, must be below %d\n", sum < TICKMS ? "OK  " : "FAIL", sum, TICKMS);
	printf("%s lines cut: %d, must be 0\n", cuts ? "FAIL" : "OK  ", cuts);
	printf("%s status: %d B, must be at most %d\n", bytes <= DWMSTATUS ? "OK  " : "FAIL", bytes, DWMSTATUS);
	for (unsigned int i = 0; i < LENGTH(rule); i++) {
		printf("%s %s\n", rule[i].got == rule[i].want ? "OK  " : "FAIL", rule[i].label);
		fail |= rule[i].got != rule[i].want;
	}
	fail |= sum >= TICKMS || cuts || bytes > DWMSTATUS;
	puts(fail ? "FAIL" : "PASS");
	return fail;
}

#ifndef __OpenBSD__
/* this signal handler should do nothing */
void dummysighandler(int signum)
{
    return;
}
#endif

void sighandler(int signum, siginfo_t *si, void *ucontext)
{
	char button[12];

	if (si->si_value.sival_int) {
		snprintf(button, sizeof(button), "%d", si->si_value.sival_int);
		setenv("BUTTON", button, 1);
	}
	getsigcmds(signum-SIGPLUS);
	unsetenv("BUTTON");
	writestatus();
}

void termhandler(int signum)
{
	statusContinue = 0;
}

int main(int argc, char** argv)
{
	int test = 0;

	for (int i = 0; i < argc; i++) {//Handle command line arguments
		if (!strcmp("-d",argv[i]))
			strncpy(delim, argv[++i], delimLen);
		else if (!strcmp("-p",argv[i]))
			writestatus = pstdout;
		else if (!strcmp("-t",argv[i]))
			test = 1;
	}
	delimLen = MIN(delimLen, strlen(delim));
	delim[delimLen++] = '\0';
	if (test)
		return testblocks();
#ifndef NO_X
	if (!setupX())
		return 1;
#endif
	signal(SIGTERM, termhandler);
	signal(SIGINT, termhandler);
	statusloop();
#ifndef NO_X
	XCloseDisplay(dpy);
#endif
	return 0;
}

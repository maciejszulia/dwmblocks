static const Block blocks[] = {
	/*Icon*/	/*Command*/						/*Interval*/	/*Signal*/

	/* --- shown only while the pointer sits on the status --- */
	{"\004CLD \001",	"case ${BUTTON:-} in 1) notify-send 'Claude usage' \"$(/home/ms/.local/bin/cc-usage | tr -d '\\001-\\005')\" ;; esac; /home/ms/.local/bin/cc-usage",	30,	9},
	{"\004CDX \001",	"case ${BUTTON:-} in 1) notify-send 'Codex usage' \"$(/home/ms/.local/bin/codex-usage | tr -d '\\001-\\005')\" ;; esac; /home/ms/.local/bin/codex-usage",	60,	10},
	{"\004RAM \001",	"free -h | awk '/^Mem/ { print $3\"/\"$2 }' | sed s/i//g",	10,		0},
	{"\004PNG\001",	"/home/ms/.local/bin/ping-artix",				2,		0},
	{"\004DSK \001",	"df -h / | awk 'NR==2{print $3\"/\"$2}'",		300,		0},
	{"\004BAT \001",	"case ${BUTTON:-} in 1) p=$(cat /sys/class/power_supply/BAT0/power_now 2>/dev/null || true); [ -n \"$p\" ] && p=$(awk -v p=\"$p\" 'BEGIN { printf \"%.2f W\", p / 1000000 }') || p=n/a; notify-send 'Battery' \"Status: $(cat /sys/class/power_supply/BAT0/status 2>/dev/null || echo unknown)\nCapacity: $(cat /sys/class/power_supply/BAT0/capacity 2>/dev/null || echo unknown)%\nPower draw: $p\" ;; esac; cap=$(cat /sys/class/power_supply/BAT0/capacity 2>/dev/null || echo 100); st=$(cat /sys/class/power_supply/BAT0/status 2>/dev/null || echo Charging); if [ \"$cap\" -le 20 ] && [ \"$st\" != \"Charging\" ]; then if [ $(( $(date +%s) % 2 )) -eq 0 ]; then printf '\\003%d%%\\001' \"$cap\"; else printf \"%d%%\" \"$cap\"; fi; else printf \"%d%%\" \"$cap\"; fi",	1,	11},

	/* ponytail: a block with no command is the \037 marker, i.e. the fold line */
	{"", NULL, 0, 0},

	/* --- always on the bar; owner 27.11.2026: two sections only, power and weather; the forecast leads the weather
	 * section and the fact's padding trails it, so no gap splits the section --- */
	{"\004VPN \001",	"case ${BUTTON:-} in 1) if ip link show mvd >/dev/null 2>&1; then sudo -n wg-quick down mvd; else sudo -n wg-quick up mvd; fi >/dev/null 2>&1 ;; esac; if ip link show mvd >/dev/null 2>&1; then printf '\\005ON\\001'; else echo OFF; fi",	5,	16},
	{"\004CPU \001",	"/home/ms/.local/bin/cpu",					5,		0},	/* fan clicks off for now; 17 restores them */
	{"\004GPU \001",	"/home/ms/.local/bin/gpu",					5,		0},
	{"\004VOL \001",	"/home/ms/.local/bin/volume",					1,		13},
	/* ponytail: BRI sits right of VOL so VOL grows leftwards into CPU; VOL/BRI print 4 columns so a
	 * mis-aimed wheel tick lands on the same block. CPU (signal 17, off while the fan is
	 * hidden) steps the fan floor. Signals start at 9: bytes 6-8 are the forecast colours in dwm. */
	{"\004BRI \001",	"/home/ms/.local/bin/brightness",				0,		14},
	{"",	"case ${BUTTON:-} in 3) notify-send 'Power' \"$(/home/ms/.local/bin/energy facts | tr -d '\\001-\\010')\" ;; esac; /home/ms/.local/bin/energy bar",	5,	18},
	{"",	"case ${BUTTON:-} in 1) /home/ms/.local/bin/weather --ack ;; 4) /home/ms/.local/bin/weather --turn 1 ;; 5) /home/ms/.local/bin/weather --turn -1 ;; 3) notify-send 'Weather forecast' \"$(/home/ms/.local/bin/weather --facts)\" ;; esac; printf '%s  %s\\n' \"$(/home/ms/.local/bin/forecast3)\" \"$(/home/ms/.local/bin/weather)\"",	1,	15},
	/* owner 09.12.2026: block FIN, an exception to the two-section rule (answer F3): income, costs and profit
	   of the campsite's day with the 7-day forecast; right click shows the details */
	{"\004FIN \001",	"/home/ms/.local/bin/fin",					60,		20},
	/* owner 04.12.2026: third section QPU, an exception to the two-section rule (answer P1) */
	{"\004QPU \001",	"/home/ms/.local/bin/qpu",					60,		19},
	{"",	"LC_TIME=pl_PL.utf8 date '+%a %d.%m %H:%M:%S'",			1,		0},
};
static char delim[] = "  ";
static unsigned int delimLen = 5;

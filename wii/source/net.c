/* The link with the PC: finds it on the network, pairs once with a code, then asks it for news.
 * Everything runs in its own thread; the screens only see questions and answers. */
#define _GNU_SOURCE /* strcasestr */
#include <errno.h>
#include <malloc.h>
#include <network.h>
#include <ogc/lwp.h>
#include <ogc/mutex.h>
#include <sys/stat.h>
#include <unistd.h>
#include "app.h"

/* The console's own numbers for net_poll(): not those of <poll.h>. */
#define CAN_READ 1
#define CAN_WRITE 8
#define BEACON_PORT 8015
#define MAX_ANSWER (6 * 1024 * 1024)
volatile int link_state;
volatile bool games_changed;
char pair_code[5] = "0000";

static lwp_t thread = LWP_THREAD_NULL;
static mutex_t lock;
static volatile bool running, pairing, fast;
static struct { int what; char method[8], path[64]; char *body; } asked[8];
static Reply answered[8];
static int asked_n, answered_n;
static struct { char id[24], ip[20]; int port; u64 seen; char nonce[33]; } pcs[6];
static int pc_count, beacon = -1, silent, refused;
static u64 last_state, last_pair, last_heard;
static int games_seen = -1;

/* ------------------------------------------------------------- HTTP, one question at a time */

static bool wait_for(s32 s, u32 what, int ms)
{
	for (u64 end = gettime() + millisecs_to_ticks(ms); running && gettime() < end;) {
		struct pollsd p = { s, what, 0 };
		s32 r = net_poll(&p, 1, 100);
		if (r < 0)
			return false;
		if (r > 0 && (p.revents & what))
			return true;
		if (r > 0 && p.revents)
			return what == CAN_READ; /* closed: let recv() say so */
	}
	return false;
}

static s32 dial(const char *ip, int port)
{
	s32 s = net_socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
	if (s < 0)
		return s;
	struct sockaddr_in a = { .sin_len = 8, .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = inet_addr(ip) };
	u32 on = 1;
	net_ioctl(s, FIONBIO, &on);
	for (u64 end = gettime() + millisecs_to_ticks(4000); running;) {
		s32 r = net_connect(s, (struct sockaddr *)&a, 8);
		if (r >= 0 || r == -EISCONN)
			return s;
		if ((r != -EINPROGRESS && r != -EALREADY && r != -EAGAIN) || gettime() > end)
			break;
		usleep(15000);
	}
	net_close(s);
	return -1;
}

static bool send_all(s32 s, const char *d, int n)
{
	while (n > 0) {
		s32 r = net_send(s, d, n > 4096 ? 4096 : n, 0);
		if (r == -EAGAIN) {
			if (!wait_for(s, CAN_WRITE, 5000))
				return false;
			continue;
		}
		if (r <= 0)
			return false;
		d += r;
		n -= r;
	}
	return true;
}

/* Returns the status (200...), or a negative number when nobody answers. Free *out. */
static int http(const char *ip, int port, const char *method, const char *path, const char *body, char **out, u32 *size)
{
	char head[400];
	*out = NULL;
	*size = 0;
	s32 s = dial(ip, port);
	if (s < 0)
		return -1;
	int len = body ? strlen(body) : 0;
	int n = snprintf(head, sizeof head, "%s %s HTTP/1.0\r\nHost: %s\r\nX-Wiimagine: %s\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: %d\r\n\r\n",
		method, path, ip, settings.token, len);
	int status = -2;
	char *buf = NULL;
	if (send_all(s, head, n) && send_all(s, body, len)) {
		u32 room = 16384, got = 0, at = 0, want = 0;
		buf = memalign(32, room);
		while (buf && running) {
			if (!wait_for(s, CAN_READ, 9000))
				break;
			u32 most = room - got - 1;
			s32 r = net_recv(s, buf + got, most > 16384 ? 16384 : most, 0);
			if (r == -EAGAIN)
				continue;
			if (r <= 0)
				break;
			got += r;
			buf[got] = 0;
			if (!at) {
				char *e = strstr(buf, "\r\n\r\n");
				if (!e) {
					if (got > 4000)
						break;
					continue;
				}
				at = e + 4 - buf;
				*e = 0;
				char *l = strcasestr(buf, "content-length:");
				want = l ? strtoul(l + 15, NULL, 10) : 0;
				if (sscanf(buf, "HTTP/%*d.%*d %d", &status) != 1 || want > MAX_ANSWER) {
					status = -3;
					break;
				}
				/* The answer alone, aligned: it may be a program or a picture. */
				char *whole = memalign(32, (want + 64) & ~31);
				if (!whole)
					break;
				got -= at;
				if (got > want)
					got = want;
				memcpy(whole, buf + at, got);
				free(buf);
				buf = whole;
				room = want + 1;
				at = 1;
			}
			if (got >= want) {
				buf[want] = 0;
				*out = buf;
				*size = want;
				buf = NULL;
				break;
			}
		}
	}
	free(buf);
	net_close(s);
	return *out ? status : status > 0 ? -4 : status;
}

/* ------------------------------------------------------------- finding PCs */

/* Our PC has a new address, or somebody says so: only the PC can sign it with the key we share. */
static bool signed_by_pc(const char *t, const char *ip, int port)
{
	char text[80], proof[65], name[4], got[80];
	snprintf(text, sizeof text, "ici:%s:%s:%d", settings.pc_id, ip, port);
	hmac_hex(settings.token, text, proof);
	for (int i = 0; i < 8 && settings.token[0]; i++) {
		snprintf(name, sizeof name, "p%d", i);
		if (field(t, name, got, sizeof got) && !strcmp(got, proof))
			return true;
	}
	return false;
}

static void listen_beacons(void)
{
	char t[1024];
	struct sockaddr_in from;
	if (beacon < 0) {
		beacon = net_socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
		if (beacon < 0)
			return;
		struct sockaddr_in a = { .sin_len = 8, .sin_family = AF_INET, .sin_port = htons(BEACON_PORT), .sin_addr.s_addr = INADDR_ANY };
		u32 on = 1;
		net_ioctl(beacon, FIONBIO, &on);
		if (net_bind(beacon, (struct sockaddr *)&a, 8) < 0) {
			net_close(beacon);
			beacon = -1;
			return;
		}
	}
	for (int k = 0; k < 8; k++) {
		socklen_t l = 8;
		s32 n = net_recvfrom(beacon, t, sizeof t - 1, 0, (struct sockaddr *)&from, &l);
		if (n <= 0)
			return;
		t[n] = 0;
		char id[24];
		if (strncmp(t, "WIIMAGINE1\n", 11) || !field(t, "id", id, sizeof id) || !id[0])
			continue;
		int i = 0;
		while (i < pc_count && strcmp(pcs[i].id, id))
			i++;
		if (i == pc_count) {
			if (pc_count == 6)
				continue;
			pc_count++;
			strcpy(pcs[i].id, id);
			pcs[i].nonce[0] = 0;
		}
		u32 ip = ntohl(from.sin_addr.s_addr);
		snprintf(pcs[i].ip, sizeof pcs[i].ip, "%u.%u.%u.%u", (unsigned)(ip >> 24), (unsigned)(ip >> 16 & 255), (unsigned)(ip >> 8 & 255), (unsigned)(ip & 255));
		pcs[i].port = field_int(t, "port", 80);
		pcs[i].seen = gettime();
		if (!strcmp(id, settings.pc_id) && (strcmp(settings.pc_ip, pcs[i].ip) || settings.pc_port != pcs[i].port) && signed_by_pc(t, pcs[i].ip, pcs[i].port)) {
			strcpy(settings.pc_ip, pcs[i].ip);
			settings.pc_port = pcs[i].port;
			settings_save();
		}
	}
}

static void new_code(void)
{
	snprintf(pair_code, sizeof pair_code, "%04d", wm_rand(10000));
	refused = 0;
	for (int i = 0; i < pc_count; i++)
		pcs[i].nonce[0] = 0;
}

/* The Wii shows the code, the player types it on the PC. Each side proves it knows it. */
static void pair_step(void)
{
	char text[128], proof[65], body[256], got[80], *answer;
	u32 size;
	link_state = LINK_PAIRING;
	if (ticks_to_millisecs(gettime() - last_pair) < 1000)
		return;
	last_pair = gettime();
	for (int i = 0; i < pc_count && pairing; i++) {
		if (ticks_to_millisecs(gettime() - pcs[i].seen) > 12000)
			continue;
		if (!pcs[i].nonce[0]) {
			for (int k = 0; k < 32; k++)
				pcs[i].nonce[k] = "0123456789abcdef"[(rand() ^ (int)gettime()) & 15];
			pcs[i].nonce[32] = 0;
		}
		snprintf(text, sizeof text, "wii:%s:%s", settings.wii_id, pcs[i].nonce);
		hmac_hex(pair_code, text, proof);
		snprintf(body, sizeof body, "wii=%s\nnonce=%s\npreuve=%s\n", settings.wii_id, pcs[i].nonce, proof);
		int st = http(pcs[i].ip, pcs[i].port, "POST", "/wii/relier", body, &answer, &size);
		if (st == 200) {
			char token[40];
			if (field(answer, "cle", token, sizeof token) && strlen(token) == 32 && field(answer, "preuve", got, sizeof got)) {
				snprintf(text, sizeof text, "pc:%s:%s", pcs[i].nonce, token);
				hmac_hex(pair_code, text, proof);
				if (!strcmp(got, proof)) {
					strcpy(settings.token, token);
					strcpy(settings.pc_id, pcs[i].id);
					strcpy(settings.pc_ip, pcs[i].ip);
					settings.pc_port = pcs[i].port;
					settings_save();
					pairing = false;
					games_seen = -1;
					silent = 0;
					link_state = LINK_OK;
				} else if (++refused >= 5)
					new_code();
			}
		} else if (st == 403 && ++refused >= 5) /* a wrong code was typed: after five, another one */
			new_code();
		free(answer);
	}
}

/* ------------------------------------------------------------- games from the PC */

static bool fetch(const char *path, char **d, u32 *size) { return http(settings.pc_ip, settings.pc_port, "GET", path, NULL, d, size) == 200; }

static bool tidy_id(const char *s)
{
	int n = strspn(s, "abcdefghijklmnopqrstuvwxyz0123456789-");
	return n > 0 && n < 28 && !s[n];
}

static bool same_file(const char *path, u32 size, u32 crc)
{
	struct stat st;
	u32 n;
	if (stat(path, &st) || (u32)st.st_size != size)
		return false;
	void *d = read_file(path, &n);
	bool ok = d && n == size && crc32_of(0, d, n) == crc;
	free(d);
	return ok;
}

/* A changed disc game: a small archive for Riivolution. Only its own two places may be written. */
static bool unpack(const u8 *d, u32 size, const char *id)
{
	char ok1[64], ok2[64], path[160];
	snprintf(ok1, sizeof ok1, "riivolution/wiimagine-%s.xml", id);
	snprintf(ok2, sizeof ok2, "wiimagine/mods/%s/", id);
	if (size < 8 || memcmp(d, "WMPK", 4))
		return false;
	mkdir("sd:/riivolution", 0777);
	mkdir(ROOT "/mods", 0777);
	u32 n = *(u32 *)(d + 4), at = 8;
	while (n--) {
		if (at + 8 > size)
			return false;
		u32 name = *(u32 *)(d + at), len = *(u32 *)(d + at + 4);
		at += 8;
		if (name >= 120 || name > size - at || len > size - at - name)
			return false;
		snprintf(path, sizeof path, "sd:/%.*s", (int)name, d + at);
		if (strstr(path, "..") || (strcmp(path + 4, ok1) && strncmp(path + 4, ok2, strlen(ok2))))
			return false;
		for (char *p = path + 4; (p = strchr(p, '/')); p++) {
			*p = 0;
			mkdir(path, 0777);
			*p = '/';
		}
		if (!write_file(path, d + at + name, len))
			return false;
		at += (name + len + 3) & ~3;
	}
	return true;
}

static bool sync_one(const char *id)
{
	char path[128], url[80], *card, *d;
	u32 size, n;
	snprintf(url, sizeof url, "/wii/jeux/%s/fiche", id);
	if (!fetch(url, &card, &n)) {
		free(card);
		return false;
	}
	snprintf(path, sizeof path, ROOT "/jeux/%s", id);
	mkdir(path, 0777);
	bool ok = true, disc = field_int(card, "disque", 0);
	for (char *p = card; ok && (p = strstr(p, "version=")); p++) {
		int v;
		unsigned want, crc;
		if ((p != card && p[-1] != '\n') || sscanf(p, "version=%d|%u|%x|", &v, &want, &crc) != 3)
			continue;
		snprintf(path, sizeof path, ROOT "/jeux/%s/v%d.%s", id, v, disc ? "pak" : "dol");
		if (same_file(path, want, crc))
			continue;
		snprintf(url, sizeof url, "/wii/jeux/%s/v%d", id, v);
		ok = fetch(url, &d, &size) && size == want && crc32_of(0, d, size) == crc && (!disc || unpack((u8 *)d, size, id)) && write_file(path, d, size);
		free(d);
	}
	if (ok) {
		snprintf(url, sizeof url, "/wii/jeux/%s/jaquette", id);
		if (fetch(url, &d, &size)) {
			snprintf(path, sizeof path, ROOT "/jeux/%s/jaquette.px", id);
			ok = write_file(path, d, size);
		}
		free(d);
	}
	/* The card last: a game with a card is complete. */
	if (ok) {
		snprintf(path, sizeof path, ROOT "/jeux/%s/fiche.txt", id);
		ok = write_file(path, card, n);
	}
	free(card);
	return ok;
}

static bool sync_games(void)
{
	char *list, id[28], path[96];
	u32 size;
	bool all = true;
	if (!fetch("/wii/jeux", &list, &size)) {
		free(list);
		return false;
	}
	for (char *p = list; *p && running; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p)) {
		int rev, have = -1;
		if (sscanf(p, "%27[^|\n]|%d", id, &rev) != 2 || !tidy_id(id))
			continue;
		snprintf(path, sizeof path, ROOT "/jeux/%s/fiche.txt", id);
		char *t = read_file(path, NULL);
		if (t)
			have = field_int(t, "revision", -1);
		free(t);
		if (have == rev)
			continue;
		if (sync_one(id))
			games_changed = true;
		else
			all = false;
	}
	free(list);
	return all;
}

/* ------------------------------------------------------------- the thread */

static void answer(int what, int status, char *body, u32 size)
{
	LWP_MutexLock(lock);
	if (answered_n < 8)
		answered[answered_n++] = (Reply){ what, status, body, size };
	else
		free(body);
	LWP_MutexUnlock(lock);
}

static void heard(int status)
{
	if (status == 401) { /* the PC does not know this Wii any more */
		settings.token[0] = 0;
		settings_save();
		link_state = LINK_ALONE;
	} else if (status > 0) {
		silent = 0;
		last_heard = gettime();
		link_state = LINK_OK;
	} else if (++silent >= 3)
		link_state = LINK_SEARCHING;
}

static void *work(void *arg)
{
	bool up = false;
	char *d;
	u32 size;
	while (running) {
		if (!up) {
			char ip[16] = "", mask[16] = "", gate[16] = "";
			link_state = LINK_NONE;
			up = net_init() >= 0 && if_config(ip, mask, gate, true, 10) >= 0;
			if (!up) {
				for (int i = 0; i < 30 && running; i++)
					usleep(100000);
				continue;
			}
			link_state = settings.token[0] ? LINK_SEARCHING : LINK_ALONE;
		}
		listen_beacons();
		if (pairing) {
			pair_step();
			usleep(60000);
			continue;
		}
		if (link_state == LINK_PAIRING)
			link_state = settings.token[0] ? LINK_SEARCHING : LINK_ALONE;
		LWP_MutexLock(lock);
		bool some = asked_n > 0;
		typeof(asked[0]) q = asked[0];
		if (some)
			memmove(asked, asked + 1, --asked_n * sizeof asked[0]);
		LWP_MutexUnlock(lock);
		if (some) {
			int st = settings.token[0] ? http(settings.pc_ip, settings.pc_port, q.method, q.path, q.body, &d, &size) : (d = NULL, size = 0, -1);
			free(q.body);
			heard(st);
			answer(q.what, st, d, size);
			continue;
		}
		if (settings.token[0] && settings.pc_ip[0] && ticks_to_millisecs(gettime() - last_state) > (fast ? 900 : 4000)) {
			last_state = gettime();
			int st = http(settings.pc_ip, settings.pc_port, "GET", "/wii/etat", NULL, &d, &size);
			heard(st);
			if (st == 200) {
				int rev = field_int(d, "jeux", -1);
				answer(ASK_STATE, st, d, size);
				if (rev != games_seen && sync_games())
					games_seen = rev;
			} else
				free(d);
		}
		usleep(40000);
	}
	if (beacon >= 0)
		net_close(beacon);
	beacon = -1;
	return NULL;
}

void net_start(void)
{
	LWP_MutexInit(&lock, false);
	running = true;
	LWP_CreateThread(&thread, work, NULL, NULL, 48 * 1024, 40);
}

void net_stop(void)
{
	running = false;
	if (thread != LWP_THREAD_NULL)
		LWP_JoinThread(thread, NULL);
	thread = LWP_THREAD_NULL;
	net_deinit();
}

void net_pair(bool wanted)
{
	if (wanted && !pairing)
		new_code();
	pairing = wanted;
}

void net_fast(bool f) { fast = f; }

void net_ask(int what, const char *method, const char *path, const char *body)
{
	LWP_MutexLock(lock);
	if (asked_n < 8) {
		asked[asked_n].what = what;
		snprintf(asked[asked_n].method, sizeof asked[0].method, "%s", method);
		snprintf(asked[asked_n].path, sizeof asked[0].path, "%s", path);
		asked[asked_n++].body = body ? strdup(body) : NULL;
	}
	LWP_MutexUnlock(lock);
}

bool net_reply(Reply *r)
{
	LWP_MutexLock(lock);
	bool some = answered_n > 0;
	if (some) {
		*r = answered[0];
		memmove(answered, answered + 1, --answered_n * sizeof answered[0]);
	}
	LWP_MutexUnlock(lock);
	return some;
}

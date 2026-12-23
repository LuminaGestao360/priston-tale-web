#ifndef PT_PLAYERS_ONLINE_H
#define PT_PLAYERS_ONLINE_H
#include <stdint.h>

// ASCII account IDs are case insensitive. Never export their values.
inline bool PtOnlineSameAccount(const char *a, const char *b) {
	for (; *a && *b; ++a, ++b) {
		char x = *a, y = *b;
		if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
		if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
		if (x != y) return false;
	}
	return *a == *b;
}

template <typename Player>
inline bool PtOnlinePresent(const Player &p, uint32_t now) {
	return p.lpsmSock && p.lpsmSock->sock && !p.SystemLine &&
		p.TransInfoFlag && p.dwObjectSerial && p.szID[0] && p.szName[0] &&
		(int32_t)(now - (uint32_t)p.dwLastRecvTime) <= 60000;	// signed: a packet may arrive just after "now" was read
}

// Called under cSerSection, after the normal disconnect processing.
template <typename Player>
int PtCountPlayersOnline(const Player *players, int slots, uint32_t now) {
	int total = 0;
	for (int i = 0; i < slots; ++i) {
		if (!PtOnlinePresent(players[i], now)) continue;
		bool duplicate = false;
		for (int j = 0; j < i; ++j) {
			if (PtOnlinePresent(players[j], now) &&
				PtOnlineSameAccount(players[i].szID, players[j].szID)) {
				duplicate = true;
				break;
			}
		}
		if (!duplicate) ++total;
	}
	return total;
}
#endif

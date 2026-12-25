// Contas.h - see Contas.cpp
#pragma once
enum {
	CONTAS_OFF ,			// nobody answers for the site here: as before, the first password is the account's
	CONTAS_YES ,			// the site has this ID and this is its password
	CONTAS_PASSWORD ,		// the site has this ID, with another password
	CONTAS_FREE ,			// the site does not have this ID
	CONTAS_WAITING ,		// no answer this time
};
int Contas_Ask( const char *szID , const char *szPassword );	// waits for the answer: only from the login thread

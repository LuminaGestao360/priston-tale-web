// Castelo.h - see Castelo.cpp
#pragma once
class rsPLAYINFO;
int Castelo_Minutes();											// how long a war lasts
void Castelo_OnLoad();											// BlessCastle.dat was read
void Castelo_Tax( rsPLAYINFO *p , int price , int where );		// the tax over a price just paid
void Castelo_TaxIn( int total );								// a payment that came with the tax in it
void Castelo_Count( rsPLAYINFO *p , int points , int kills );
void Castelo_Desk( rsPLAYINFO *p );								// Anders
int Castelo_Setup( rsPLAYINFO *p , int tax , int skill , const int *guard , const int *tower );	// 0: done
void Castelo_Tick();
int Castelo_ChatCommand( rsPLAYINFO *p , char *szChatCommand );

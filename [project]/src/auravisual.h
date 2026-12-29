// auravisual.h - the auras seen in the game (auravisual.cpp). The server decides who wears one
// (SrcServer\Aura.cpp); here they are only asked for and drawn.
#pragma once

extern int PtAura_Setting;			// the page's Auras setting: 0 off, 1 light, 2 full

class smSTAGE3D;
class smCHAR;
class smPAT3D;

int PtAura_MyWings( int *lpLevel );			// the wings the player himself wears (0 none), as the server says: for their bonus
int PtAura_MyFeathers();						// how far his wing has come, 0..80 feathers (sinAsaBonus.h), whatever he wears
void PtAura_Line( const char *szLine );		// "#PTAURA|name|aura|wings|wings level|aura level|bodas|spouse|feathers" from the server (netplay.cpp)
void PtAura_Frame();						// once a frame in the game: asks the server now and then
void PtAura_Draw( smSTAGE3D *ground0, smSTAGE3D *ground1 );		// after the world
void PtAura_Body( smCHAR *c, smPAT3D *skel );	// smCHAR::Draw, the body just drawn: where its back is, for the wings
// the bosses of a whole map (rsIS_WORLD_BOSS): their aura is drawn by PtAura_Draw
void PtBoss_Quake( smCHAR *c, int power );		// it struck or fell: the ground shakes for who is near
int  PtBoss_Glass( smCHAR *c, int step=0 );		// added to its Color_A: it turns to glass while it hides the player. step: once a frame, before it is drawn
void PtBoss_Shake( int *turn, int *tilt );		// Winmain.cpp, every picture: what the shaking adds to the camera's angles
void PtAura_DrawTest( smSTAGE3D *ground );	// login screen, only with ?auratest: all of them in a row

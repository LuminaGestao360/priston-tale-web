// modelload.h - models read a piece at a time while playing: the pets (Pet.cpp) and the mounts (Mount.cpp).
//
// Reading one at once stopped the game for its files, one after the other, and then for all its pictures; the sound
// is mixed on the same thread, so it broke up too. Here the files are asked for in the background and each piece is
// read in a picture of its own. The work is in character.cpp, with the loader of the other models (celular.md).
#pragma once

class smPAT3D;

#define PTMODEL_FILE	128

struct PTMODELLOAD {
	char	szBone[PTMODEL_FILE];	// skeleton and motion (.smb), "" none
	char	szMesh[PTMODEL_FILE];	// (.smd)
	char	szOther[PTMODEL_FILE];	// one more skeleton (the rider's), "" none
	smPAT3D	*Bone, *Mesh, *Other;
	int		Step, Texture;			// how far it is
	struct PTMODELFILE *File;	// the skeleton being read (smObj3d.cpp)
};

int  PtModel_Step( PTMODELLOAD *lpLoad );		// 0 not all here yet, 1 ready to draw, -1 a file is missing
int  PtModel_Here( const char *szFile );		// is this file here? If not, its download starts

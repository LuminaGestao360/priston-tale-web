// The maps where players fight each other (pvp.md, SrcServer\Pvp.cpp). Rival Ground (83) is the Torneio's.
#pragma once

#define PVP_FIELD_TORNEIO	83		// Rival Ground (SrcServer\Torneio.cpp)
#define PVP_FIELD_ARENA		94		// the same map moved (tools/pvp/arena.py): duels and the Arena
#define PVP_FIELD_WAR1		70		// Ricarten Esquecida (old\forest\o_village-2f): Zona de Guerra, lower levels
#define PVP_FIELD_WAR2		67		// Castelo Esquecido (old\castle\o_castle): Zona de Guerra, level 100 up

// Pvp.cpp's own maps
#define PVP_IS_FIELD( f )	( (f)==PVP_FIELD_ARENA || (f)==PVP_FIELD_WAR1 || (f)==PVP_FIELD_WAR2 )

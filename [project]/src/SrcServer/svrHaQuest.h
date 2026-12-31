/*----------------------------------------------------------------------------*
*	The items of the beginner's quests that go straight to the bag. All the other prizes of the
*	game's own quests are in MissoesBasicas.txt, through the Item Distributor (Basicas.cpp).
*-----------------------------------------------------------------------------*/
	// a quest that the last save already had as done gives nothing again
	if ( lpTransCommand->LParam==2 && (
		( lpTransCommand->WParam==HAQUEST_CODE_ELEMENTARY_A && ( lpPlayInfo->QuestLog[1]&QUESTBIT_ELEMENTARY_A ) ) ||
		( lpTransCommand->WParam==HAQUEST_CODE_ELEMENTARY_B && ( lpPlayInfo->QuestLog[1]&QUESTBIT_ELEMENTARY_B ) ) ||
		( lpTransCommand->WParam==HAQUEST_CODE_ELEMENTARY_D && ( lpPlayInfo->QuestLog[1]&QUESTBIT_ELEMENTARY_D ) ) ) )
		return TRUE;

	switch( lpTransCommand->WParam )
	{
		case HAQUEST_CODE_ELEMENTARY_A:
			if ( lpTransCommand->LParam==1 )
				rsPutItem( lpPlayInfo , sinQT1|sin15 );			// the cake for the guard
			if ( lpTransCommand->LParam==2 ) {
				rsPutItem( lpPlayInfo , sinPL1|sin02 , 15 );	// medium potions: more would not fit in the weight of a level 1 bag and would fall to the ground
				rsPutItem( lpPlayInfo , sinPS1|sin02 , 15 );
				rsPutItem( lpPlayInfo , sinPM1|sin02 , 15 );
			}
			break;
		case HAQUEST_CODE_ELEMENTARY_B:
			if ( lpTransCommand->LParam==2 )
				rsPutItem( lpPlayInfo , sinOA2|sin02 , lpPlayInfo->smCharInfo.JOB_CODE );
			break;
		case HAQUEST_CODE_ELEMENTARY_D:
			if ( lpTransCommand->LParam==2 ) {
				rsPutItem( lpPlayInfo , sinOA1|sin06 , lpPlayInfo->smCharInfo.JOB_CODE );
				rsPutItem( lpPlayInfo , sinOR1|sin06 , lpPlayInfo->smCharInfo.JOB_CODE );
				rsPutItem( lpPlayInfo , sinOR1|sin06 , lpPlayInfo->smCharInfo.JOB_CODE );
			}
			break;
	}

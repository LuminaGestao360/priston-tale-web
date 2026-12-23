#ifndef SIN_ITEM_WANT_H
#define SIN_ITEM_WANT_H
// The pictures of items, asked for ahead (celular.md). A picture used to be downloaded when the item was put in the
// bag or on a shelf, one after the other, with the game stopped. An item on the ground asks for its picture when it
// appears; a shelf, a trade or the bag asks for all of its own together before the first is opened.
#ifdef PT_WEB
void sinWantItemImage( DWORD CODE );		// sinSubMain.cpp
#else
#define sinWantItemImage( CODE )
#endif
#endif

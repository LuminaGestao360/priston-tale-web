// ptgfx_aura.cpp - the auras round the players (auravisual.cpp says who wears which): the
// light on the ground under them, flames, sparks, feathers, stars, banners, crystals; and the wings
// on their backs.
//
// Nothing is loaded: every shape is made in the pixel shader, in one draw call for all the
// auras on the screen. The pieces are quads built here each frame from the time alone (no
// state to keep), placed in the world, projected like the game's own vertices and tested
// against its depth without writing it: walls and the character hide what is behind them.

#include <stdio.h>
#include <math.h>
#include <string.h>
#include "ptgfx_internal.h"

// Shapes (aV.z in the shader). From FX_FLOOR on: the drawing on the ground, FX_FLOOR + aura number
enum { FX_GLOW, FX_STAR, FX_FEATHER, FX_FLAME, FX_LINE, FX_CRYSTAL, FX_BANNER, FX_CROWN, FX_MIST, FX_BEAM, FX_BOLT,
	FX_PLUME, FX_LEAF, FX_SHARD, FX_FIREPLUME, FX_WATER, FX_EYEPLUME,		// pieces of wings, long and narrow
	FX_WEB, FX_BONE, FX_BUTTERFLY, FX_BUTTERFLY2, FX_HALO, FX_CURTAIN, FX_RIBBON,
	FX_HEART, FX_PETAL, FX_THREAD, FX_BLADE, FX_FLOOR = 40 };

static const char *s_AuraVS =
	"uniform mat3 uRot; uniform vec4 uProj; uniform vec2 uZQ; uniform vec2 uScreen;\n"
	"in vec4 aP; in vec4 aV; in vec4 aC; in vec3 aL;\n"
	"out vec2 vP; out vec4 vC; out vec3 vL; out vec3 vR; out float vE; flat out int vKind; flat out float vSeed;\n"
	"void main() {\n"
	"	vec3 c = uRot*aP.xyz; vE = aP.w; vL = aL; vR = aP.xyz;\n"
	"	vP = aV.xy; vC = aC; vKind = int( aV.z + 0.5 ); vSeed = aV.w;\n"
	"	if ( c.z<24.0 ) { gl_Position = vec4( 0.0, 0.0, 2.0, 1.0 ); return; }\n"		// beyond the far plane: not drawn
	"	vec2 px = vec2( uProj.z*(1.0 + uProj.x*c.x/c.z), uProj.w*(1.0 - uProj.y*c.y/c.z) );\n"
	"	float zb = uZQ.x + uZQ.y/( vKind>=40 ? c.z - 5.0 : c.z );\n"					// the ground's drawing: over the ground
	"	gl_Position = vec4( ((px.x+0.5)/uScreen.x*2.0-1.0)*c.z, ((px.y+0.5)/uScreen.y*2.0-1.0)*c.z,\n"
	"		(clamp( zb, 0.0, 1.0 )*0.9999*2.0-1.0)*c.z, c.z );\n"
	"}\n";

static const char *s_AuraFS =
	"in vec2 vP; in vec4 vC; in vec3 vL; in vec3 vR; in float vE; flat in int vKind; flat in float vSeed;\n"
	"uniform float uTime; uniform vec3 uTint; uniform vec4 uFog;\n"		// the world's light and haze now (ptgfx_weather.cpp)
	"out vec4 oColor;\n"
	"const float TAU = 6.2831853;\n"
	"float gPx;\n"										// size of a screen pixel in the shape's units
	"float ln( float d, float w ) { return clamp( ( w - d )/gPx + 0.5, 0.0, 1.0 )*min( 1.0, 0.45 + w/gPx ); }\n"	// a line, w half its width
	"float ring( float r, float R, float w ) { return ln( abs( r - R ), w ) + 0.35*exp( -abs( r - R )*22.0 ); }\n"
	"float seg( vec2 p, vec2 a, vec2 b ) { vec2 q = p - a, d = b - a; return length( q - d*clamp( dot( q, d )/dot( d, d ), 0.0, 1.0 ) ); }\n"
	"float hash( float n ) { return fract( sin( n*127.1 )*43758.545 ); }\n"
	"vec2 rot( vec2 p, float a ) { float s = sin( a ), c = cos( a ); return vec2( c*p.x - s*p.y, s*p.x + c*p.y ); }\n"
	// smooth noise, repeating every n cells across (for what goes round the body)
	"float hash2( vec2 p ) { return fract( sin( dot( p, vec2( 127.1, 311.7 ) ) )*43758.545 ); }\n"
	"float noise( vec2 p, float n ) {\n"
	"	vec2 i = floor( p ), f = fract( p ); f = f*f*( 3.0 - 2.0*f ); float a = mod( i.x, n ), b = mod( i.x + 1.0, n );\n"
	"	return mix( mix( hash2( vec2( a, i.y ) ), hash2( vec2( b, i.y ) ), f.x ), mix( hash2( vec2( a, i.y + 1.0 ) ), hash2( vec2( b, i.y + 1.0 ) ), f.x ), f.y );\n"
	"}\n"
	"float fbm( vec2 p ) { return noise( p, 512.0 )*0.55 + noise( p*2.1 + 7.3, 512.0 )*0.3 + noise( p*4.3 + 1.9, 512.0 )*0.15; }\n"
	// the look of the game's own textures, painted by hand: worn, uneven, deep in the shade and a little warm in the light
	"vec3 paint( vec3 k, vec2 p ) {\n"
	"	float l = dot( k, vec3( 0.3, 0.59, 0.11 ) ), n = fbm( p )*0.65 + fbm( p*3.1 + 4.0 )*0.35;\n"
	"	k = mix( vec3( l ), k, 0.84 )*( 0.5 + 0.9*n );\n"
	"	return max( mix( k*k*1.25, k, 0.62 )*vec3( 1.05, 1.0, 0.93 ), vec3( 0.0 ) );\n"
	"}\n"
	// lines of the star polygon {n/k} with its points at radius R
	"float poly( vec2 p, int n, float k, float R, float w ) {\n"
	"	float h = R*cos( 3.14159265*k/float( n ) ), m = 0.0;\n"
	"	if ( dot( p, p )>R*R*1.02 ) return 0.0;\n"
	"	for ( int i=0; i<n; i++ ) { float a = TAU*float( i )/float( n ); m = max( m, ln( abs( dot( p, vec2( cos( a ), sin( a ) ) ) - h ), w ) ); }\n"
	"	return m;\n"
	"}\n"
	// distance to a five-pointed star, points at radius r
	"float star5( vec2 p, float r ) {\n"
	"	const vec2 k1 = vec2( 0.809016994, -0.587785252 ), k2 = vec2( -0.809016994, -0.587785252 );\n"
	"	p.x = abs( p.x ); p -= 2.0*max( dot( k1, p ), 0.0 )*k1; p -= 2.0*max( dot( k2, p ), 0.0 )*k2;\n"
	"	p.x = abs( p.x ); p.y -= r;\n"
	"	vec2 ba = 0.42*vec2( 0.587785252, 0.809016994 ) - vec2( 0.0, 1.0 );\n"
	"	float h = clamp( dot( p, ba )/dot( ba, ba ), 0.0, r );\n"
	"	return length( p - ba*h )*sign( p.y*ba.x - p.x*ba.y );\n"
	"}\n"
	// made-up letters round the GM's circle: a stem and strokes chosen by the letter's number
	"float runes( vec2 p, float r ) {\n"
	"	float a = atan( p.y, p.x )/TAU*18.0, id = floor( a );\n"
	"	vec2 q = vec2( ( fract( a ) - 0.5 )*TAU/18.0*r, r - 0.86 );\n"
	"	if ( abs( q.y )>0.075 ) return 0.0;\n"
	"	float h = hash( id + 3.0 ), g = hash( id + 31.0 ), f = hash( id + 77.0 ), s = g>0.5 ? 1.0 : -1.0;\n"
	"	float d = seg( q, vec2( 0.0, -0.05 ), vec2( 0.0, 0.05 ) );\n"
	"	d = min( d, seg( q, vec2( 0.0, h>0.5 ? 0.05 : 0.0 ), vec2( 0.045*s, h>0.5 ? 0.015 : 0.04 ) ) );\n"
	"	d = min( d, seg( q, vec2( 0.045*s, 0.015 ), vec2( f>0.4 ? 0.0 : -0.04*s, -0.02 ) ) );\n"
	"	return ln( d, 0.009 );\n"
	"}\n"
	"vec4 lit( vec3 c, float a, float body ) { a = clamp( a, 0.0, 1.0 ); return vec4( c*mix( vec3( 1.0 ), vL*uTint, body )*a, a*( 0.6 + 0.4*body ) ); }\n"	// body 1: paint, lit as the characters are; 0: more of a light. Light alone would not be seen on snow
	// round a circle (a: turns), the colours of the four gods, one running into the next: Migal, Midranda, Muspell, Ramiel
	"vec3 godColor( float a ) {\n"
	"	a = fract( a )*4.0; float f = smoothstep( 0.25, 0.75, fract( a ) ); int i = int( a );\n"
	"	const vec3 g[4] = vec3[4]( vec3( 1.0, 0.26, 0.12 ), vec3( 0.3, 0.42, 1.0 ), vec3( 0.55, 0.88, 1.0 ), vec3( 0.2, 0.95, 0.5 ) );\n"
	"	return mix( g[i & 3], g[( i + 1 ) & 3], f );\n"
	"}\n"
	// the aura that evolves (k 10..17, form 1..8): small and quiet at first, one theme per form, like the wing of the same form
	"vec4 almaDrawing( int k, vec2 p, vec3 c ) {\n"
	"	float r = length( p ), t = uTime, glow = max( 0.0, 1.0 - r ); glow *= glow;\n"
	"	float a = atan( p.y, p.x )/TAU, rim = ring( r, 0.9, 0.009 );\n"
	"	vec3 w = mix( c, vec3( 1.0 ), 0.4 );\n"
	"	if ( k==10 ) {\n"									// leaves
	"		vec2 f = rot( vec2( ( fract( a*7.0 + t*0.06 ) - 0.5 )*TAU/7.0*r, r - 0.7 ), 0.8 );\n"
	"		float leaf = clamp( ( 1.0 - length( f/vec2( 0.07, 0.17 ) ) )/( gPx*12.0 ) + 0.5, 0.0, 1.0 )*( 0.5 + 0.5*smoothstep( 0.0, 0.02, abs( f.x ) ) );\n"
	"		return lit( c, leaf*0.8 + rim*0.45, 0.6 ) + lit( c, glow*0.45, 0.1 );\n"
	"	}\n"
	"	if ( k==11 ) {\n"									// fairy dust: a ring of twinkling points
	"		vec2 g = rot( p, t*0.2 )*7.0, id = floor( g ), f = fract( g ) - 0.5; float h = hash( id.x + id.y*57.0 );\n"
	"		float spark = h>0.45 ? exp( -dot( f, f )*40.0 )*( 0.5 + 0.5*sin( t*3.0 + h*90.0 ) )*smoothstep( 1.0, 0.7, r ) : 0.0;\n"
	"		return lit( w, spark, 0.0 ) + lit( c, rim*0.6 + ring( r, 0.55, 0.006 )*0.35, 0.3 ) + lit( c, glow*0.55, 0.1 );\n"
	"	}\n"
	"	if ( k==12 ) {\n"									// wind: spiral arms
	"		float s = pow( max( 0.0, sin( ( a*5.0 + r*2.4 - t*0.5 )*TAU ) ), 5.0 )*smoothstep( 1.0, 0.6, r )*smoothstep( 0.1, 0.45, r );\n"
	"		return lit( w, s*0.75, 0.15 ) + lit( c, rim*0.5 + glow*0.45, 0.1 );\n"
	"	}\n"
	"	if ( k==13 ) {\n"									// crow: a pool of shadow with a violet rim and dark feathers turning
	"		vec2 f = vec2( ( fract( a*9.0 - t*0.09 ) - 0.5 )*TAU/9.0*r, r - 0.68 ); float e = length( rot( f, 1.1 )/vec2( 0.045, 0.2 ) );\n"
	"		float feather = clamp( ( 1.0 - e )/( gPx*12.0 ) + 0.5, 0.0, 1.0 ), dark = smoothstep( 1.0, 0.35, r + 0.2*( fbm( p*3.0 + t*0.15 ) - 0.5 ) );\n"
	"		vec4 o = vec4( 0.02, 0.0, 0.05, 1.0 )*dark*0.55;\n"
	"		return o + lit( w, feather*0.7, 0.4 ) + lit( c, ring( r, 0.9, 0.016 )*0.9, 0.1 );\n"
	"	}\n"
	"	if ( k==14 ) {\n"									// crystal: two star polygons turning against each other
	"		float l = poly( rot( p, t*0.14 ), 6, 2.0, 0.82, 0.008 ) + poly( rot( p, -t*0.2 ), 8, 3.0, 0.6, 0.007 )*0.8;\n"
	"		return lit( w, l*0.9, 0.35 ) + lit( c, rim + glow*0.6, 0.1 );\n"
	"	}\n"
	"	if ( k==15 ) {\n"									// tide: ripples running outwards and foam
	"		float n = fbm( p*4.0 + t*0.2 ), wv = pow( 0.5 + 0.5*sin( ( r + 0.06*n )*26.0 - t*3.0 ), 6.0 )*smoothstep( 1.0, 0.7, r );\n"
	"		float foam = smoothstep( 0.55, 0.85, fbm( p*7.0 - t*0.3 ) )*smoothstep( 0.6, 0.92, r )*smoothstep( 1.0, 0.92, r );\n"
	"		return lit( c, wv*0.6 + smoothstep( 1.0, 0.2, r )*0.3, 0.2 ) + lit( vec3( 0.85, 0.97, 1.0 ), foam*0.8 + rim*0.5, 0.3 );\n"
	"	}\n"
	"	if ( k==16 ) {\n"									// phoenix: a sun of flame tongues
	"		float n = fbm( vec2( a*24.0, r*4.0 - t*1.4 ) ), tongue = smoothstep( 0.0, 0.3, 0.55 + 0.3*pow( abs( sin( a*TAU*6.0 + t*0.4 ) ), 3.0 ) + n*0.3 - r );\n"
	"		vec3 hot = mix( c, vec3( 1.0, 0.92, 0.55 ), smoothstep( 0.75, 0.2, r ) );\n"
	"		return lit( hot, tongue*( 0.25 + 0.5*n )*smoothstep( 0.1, 0.4, r ), 0.1 ) + lit( vec3( 1.0, 0.85, 0.4 ), ring( r, 0.92, 0.01 ) + ring( r, 0.36, 0.008 )*0.7, 0.3 ) + lit( c, glow*0.5, 0.1 );\n"
	"	}\n"
	// dragon: rings of scales round a double ring of letters, and a slow heartbeat of fire
	"	vec2 q = rot( p, t*0.14 ); float s = atan( q.y, q.x )/TAU*22.0, row = floor( r*7.0 );\n"
	"	vec2 f = vec2( fract( s + row*0.5 ) - 0.5, fract( r*7.0 ) );\n"
	"	float scale = ln( abs( length( f*vec2( 1.0, 0.9 ) - vec2( 0.0, 0.2 ) ) - 0.45 ), 0.05 )*smoothstep( 0.36, 0.5, r )*smoothstep( 0.72, 0.6, r );\n"
	"	float beat = pow( max( 0.0, sin( t*2.4 ) ), 8.0 ), wave = exp( -abs( r - fract( t*0.38 ) )*24.0 )*( 1.0 - fract( t*0.38 ) );\n"
	"	vec4 o = lit( vec3( 1.0, 0.74, 0.28 ), ring( r, 0.95, 0.012 ) + ring( r, 0.76, 0.009 ) + runes( q, r )*0.95, 0.5 );\n"
	"	o += lit( c, scale*0.8 + wave*0.7, 0.2 ) + lit( vec3( 1.0, 0.8, 0.4 ), poly( rot( p, -t*0.3 ), 8, 3.0, 0.34, 0.008 ), 0.3 );\n"
	"	return o + lit( c, glow*( 0.65 + 0.35*beat ), 0.1 );\n"
	"}\n"
	// the auras of the collection (k 18..22), bought or found and his for good
"vec4 catDrawing( int k, vec2 p, vec3 c ) {\n"
"	float r = length( p ), t = uTime, glow = max( 0.0, 1.0 - r ); glow *= glow;\n"
"	float a = atan( p.y, p.x )/TAU;\n"
"	if ( k==18 ) {\n"									// Mandala dos Ciclos: a sun, a crown of petals, a ring of water and four knots
"		vec2 q = rot( p, t*0.16 ), i = rot( p, -t*0.24 );\n"
"		float aq = atan( q.y, q.x )/TAU, ai = atan( i.y, i.x )/TAU;\n"
"		float sun = smoothstep( 0.02, -0.02, r - ( 0.24 + 0.09*pow( abs( sin( ai*TAU*5.0 ) ), 0.6 ) ) );\n"
"		float pet = smoothstep( 0.025, -0.025, r - ( 0.44 + 0.2*pow( abs( sin( aq*TAU*4.0 ) ), 0.45 ) ) )*smoothstep( 0.24, 0.32, r );\n"
"		float vein = ln( abs( abs( sin( aq*TAU*4.0 ) ) - 0.55 )*r*0.14, 0.006 )*pet;\n"
"		float knot = 0.0; for ( int n=0; n<4; n++ ) { float b = TAU*float( n )/4.0 + t*0.16; vec2 d = p - 0.82*vec2( cos( b ), -sin( b ) ); float l = length( d ); knot = max( knot, ring( l, 0.12, 0.012 ) + ring( l, 0.055, 0.008 ) ); }\n"
"		vec4 o = lit( vec3( 1.0, 0.86, 0.2 ), sun*0.9 + ring( r, 0.13, 0.008 ), 0.25 ) + lit( vec3( 0.95, 0.22, 0.85 ), pet*( 0.6 - 0.25*sun ) + vein*0.6, 0.3 );\n"
"		o += lit( c, ring( r, 0.72, 0.014 ) + ring( r, 0.79, 0.006 ) + knot + runes( q*1.14, r*1.14 )*0.7, 0.35 ) + lit( c, glow*0.45, 0.1 );\n"
"		return o;\n"
"	}\n"
"	if ( k==19 ) {\n"									// Anel do Eclipse: a dark heart and a burning ring that turns, painted in long strokes
"		float s = fract( a - t*0.16 ), n = fbm( vec2( s*24.0, r*11.0 ) ), n2 = fbm( vec2( fract( a + t*0.09 )*18.0 + 5.0, r*6.0 ) );\n"
"		float band = exp( -pow( ( r - 0.7 - 0.06*( n - 0.5 ) )*( 9.0 + 7.0*s ), 2.0 ) ), tail = 0.35 + 0.65*pow( 1.0 - s, 1.6 );\n"
"		float halo = exp( -abs( r - 0.72 )*7.0 )*( 0.5 + 0.8*n2 );\n"
"		vec4 o = vec4( 0.015, 0.0, 0.0, 1.0 )*smoothstep( 0.66, 0.4, r )*0.62;\n"
"		o += lit( mix( c, vec3( 1.0, 0.86, 0.35 ), pow( 1.0 - s, 3.0 )*band ), band*tail*( 0.55 + 0.9*n ), 0.1 );\n"
"		return o + lit( mix( c, vec3( 0.75, 0.06, 0.0 ), smoothstep( 0.72, 0.95, r ) ), halo*0.5, 0.05 );\n"
"	}\n"
"	if ( k==20 ) {\n"									// Selo Arcano: the six-pointed seal in its circles, eight clouds round it
"		vec2 q = rot( p, t*0.2 ), i = rot( p, -t*0.12 );\n"
"		float aq = atan( i.y, i.x )/TAU*8.0, id = floor( aq ); vec2 f = vec2( ( fract( aq ) - 0.5 )*TAU/8.0*0.8, r - 0.8 );\n"
"		float l = length( f ), cloud = ring( l, 0.15, 0.01 )*smoothstep( -0.04, 0.02, f.y ) + ring( length( f - vec2( 0.075, 0.02 ) ), 0.07, 0.007 ) + ring( length( f + vec2( 0.075, -0.02 ) ), 0.07, 0.007 );\n"
"		float star = poly( q, 6, 2.0, 0.64, 0.011 ) + ring( r, 0.64, 0.01 ) + ring( r, 0.73, 0.007 ) + ring( r, 0.34, 0.008 ) + ring( r, 0.11, 0.012 );\n"
"		vec4 o = lit( mix( c, vec3( 1.0 ), 0.55 ), star, 0.35 ) + lit( c, cloud*0.95 + runes( rot( p, -t*0.3 )*1.27, r*1.27 )*0.8, 0.3 );\n"
"		return o + lit( c, smoothstep( 0.74, 0.1, r )*0.34 + glow*0.3, 0.1 );\n"
"	}\n"
"	if ( k==21 ) {\n"									// Selo Carmesim: thorns of fire bursting out of a written circle
"		float n = fbm( vec2( a*36.0, r*3.0 - t*1.1 ) ), big = pow( abs( cos( a*TAU*4.0 ) ), 40.0 ), mid = pow( abs( cos( a*TAU*4.0 + TAU/4.0 ) ), 60.0 );\n"
"		float reach = 0.55 + 0.45*big + 0.28*mid + 0.3*( n - 0.5 );\n"
"		float spike = smoothstep( reach, reach - 0.3, r )*smoothstep( 0.34, 0.5, r )*( big + mid*0.8 + 0.3*smoothstep( 0.45, 0.8, n ) );\n"
"		vec2 q = rot( p, t*0.45 );\n"
"		vec4 o = lit( mix( vec3( 0.8, 0.02, 0.0 ), c, smoothstep( 0.95, 0.4, r ) ), spike*1.1, 0.1 );\n"
"		o += lit( vec3( 1.0, 0.72, 0.4 ), ring( r, 0.46, 0.012 ) + ring( r, 0.29, 0.009 ) + runes( q*2.3, r*2.3 )*0.9, 0.4 );\n"
"		o += lit( vec3( 1.0, 0.85, 0.5 ), poly( rot( p, -t*0.6 ), 5, 2.0, 0.27, 0.008 ), 0.2 );\n"
"		return o + lit( c, smoothstep( 0.6, 0.1, r )*0.4 + glow*0.55, 0.1 );\n"
"	}\n"
	// Estrela de Prata: a great star of pale stone, carved with signs, a rose light in its heart
"	vec2 q = rot( p, vSeed + sin( t*0.5 )*0.12 );\n"
"	float d = star5( q, 0.98 ), in_ = clamp( 0.5 - d/gPx, 0.0, 1.0 ), edge = exp( -abs( d )*34.0 ), inner = exp( -abs( d + 0.1 )*60.0 );\n"
"	float stone = fbm( p*5.0 + 2.0 ), heart = exp( -r*r*11.0 );\n"
"	vec4 o = lit( vec3( 0.8, 0.82, 0.9 )*( 0.7 + 0.5*stone ), in_*0.42, 0.8 ) + lit( vec3( 1.0, 0.98, 1.0 ), edge*0.95 + inner*0.6, 0.2 );\n"
"	o += lit( c, heart*0.85 + ring( r, 0.3, 0.012 ) + poly( rot( p, t*0.3 ), 5, 2.0, 0.28, 0.009 ), 0.25 ) + lit( vec3( 1.0 ), runes( rot( p, -t*0.25 )*2.0, r*2.0 )*in_*0.8, 0.4 );\n"
"	return o + lit( vec3( 0.75, 0.8, 1.0 ), exp( -max( d, 0.0 )*7.0 )*( 1.0 - in_ )*0.4, 0.05 );\n"
"}\n"
"vec4 floorDrawing( int k, vec2 p, vec3 c ) {\n"
	"	float r = length( p ), t = uTime, glow = max( 0.0, 1.0 - r ); glow *= glow;\n"
	"	if ( r>=1.0 ) return vec4( 0.0 );\n"
	"	if ( k>=18 ) return catDrawing( k, p, c );\n"
	"	if ( k>=10 ) return almaDrawing( k, p, c );\n"
	"	if ( k==7 ) {\n"								// Mestre do Jogo
	"		vec2 q = rot( p, t*0.35 ), i = rot( p, -t*0.6 );\n"
	"		float l = ring( r, 0.95, 0.011 ) + ring( r, 0.77, 0.011 );\n"
	"		vec4 o = lit( mix( c, vec3( 1.0 ), 0.25 ), l + runes( q, r ), 1.0 );\n"
	"		o += lit( c, poly( q, 8, 3.0, 0.77, 0.009 )*0.9, 0.4 );\n"
	"		o += lit( mix( c, vec3( 1.0 ), 0.5 ), poly( i, 6, 2.0, 0.52, 0.008 )*0.9, 0.6 );\n"
	"		return o + lit( c, glow*0.7, 0.1 );\n"
	"	}\n"
	"	if ( k==8 ) {\n"								// Filho dos Deuses: a compass of four long rays, one in the colour of each god, in rings of gold
	"		vec2 q = rot( p, -t*0.16 ); float a = atan( q.y, q.x )/TAU*4.0, k1 = max( 0.0, 1.0 - r ), k2 = max( 0.0, 1.0 - r*1.9 );\n"
	"		vec3 g = godColor( a/4.0 );\n"
	"		float s1 = abs( sin( ( fract( a + 0.5 ) - 0.5 )*TAU/4.0 ) )*r, s2 = abs( sin( ( fract( a ) - 0.5 )*TAU/4.0 ) )*r;\n"
	"		float ray = exp( -s1/( 0.008 + 0.11*k1*k1 ) )*sqrt( k1 ), low = exp( -s2/( 0.005 + 0.06*k2*k2 ) )*sqrt( k2 );\n"
	"		vec2 f = vec2( ( fract( a*8.0 ) - 0.5 )*TAU/32.0*r, r - 0.7 ); float e = length( rot( f, 0.5 )/vec2( 0.034, 0.075 ) );\n"
	"		float leaf = clamp( ( 1.0 - e )/( gPx*18.0 ) + 0.5, 0.0, 1.0 );\n"
	"		vec4 o = lit( mix( g, vec3( 1.0 ), 0.55*k1 ), ray*1.3, 0.1 ) + lit( mix( c, vec3( 1.0 ), 0.4 ), low*0.8, 0.2 );\n"
	"		o += lit( c, ring( r, 0.95, 0.012 ) + ring( r, 0.79, 0.008 ), 0.5 ) + lit( mix( c, vec3( 1.0 ), 0.3 ), runes( rot( p, t*0.2 ), r )*0.95, 0.6 );\n"
	"		o += lit( mix( g, vec3( 1.0, 0.9, 0.6 ), 0.35 ), leaf*0.8, 0.4 );\n"
	"		return o + lit( g, glow*0.8 + 0.22*smoothstep( 1.0, 0.5, r ), 0.1 );\n"
	"	}\n"
	"	if ( k==1 ) {\n"								// Gloria Eterna: a laurel wreath
	"		vec2 q = rot( p, t*0.3 ); float a = atan( q.y, q.x )/TAU*24.0;\n"
	"		vec2 f = rot( vec2( ( fract( a ) - 0.5 )*TAU/24.0*r, r - 0.76 ), 0.6 );\n"
	"		float e = length( f/vec2( 0.05, 0.115 ) );\n"
	"		float leaf = clamp( ( 1.0 - e )/( gPx*14.0 ) + 0.5, 0.0, 1.0 )*( 0.55 + 0.45*smoothstep( 0.0, 0.02, abs( f.x ) ) );\n"
	"		return lit( c, ring( r, 0.92, 0.012 ) + leaf*0.75, 0.55 ) + lit( c, glow*0.75, 0.1 );\n"
	"	}\n"
	"	if ( k==2 ) {\n"								// Estrela da Classe
	// starlight on the ground: five long rays and five short, a slow whirl of dust, and points that twinkle in it
	"		vec2 q = rot( p, t*0.12 ); float a = atan( q.y, q.x )/TAU*5.0;\n"
	"		float s1 = abs( sin( ( fract( a + 0.5 ) - 0.5 )*TAU/5.0 ) )*r, s2 = abs( sin( ( fract( a ) - 0.5 )*TAU/5.0 ) )*r, k1 = max( 0.0, 1.0 - r ), k2 = max( 0.0, 1.0 - r*1.7 );\n"
	"		float ray = exp( -s1/( 0.006 + 0.075*k1*k1 ) )*sqrt( k1 ) + 0.6*exp( -s2/( 0.004 + 0.05*k2*k2 ) )*sqrt( k2 );\n"
	"		vec2 w = rot( p, r*3.4 - t*0.35 ); float dust = smoothstep( 0.4, 0.85, fbm( w*vec2( 2.2, 4.6 ) + 2.0 ) )*smoothstep( 1.0, 0.5, r );\n"
	"		vec2 g = w*7.0, id = floor( g ), f = fract( g ) - 0.5; float h = hash( id.x + id.y*57.0 );\n"
	"		float spark = h>0.62 ? exp( -dot( f, f )*46.0 )*( 0.5 + 0.5*sin( t*2.6 + h*90.0 ) )*smoothstep( 1.0, 0.75, r ) : 0.0;\n"
	"		return lit( mix( c, vec3( 1.0 ), 0.45*k1 ), ray*1.25, 0.15 ) + lit( c, dust*0.6 + glow*0.55, 0.15 ) + lit( mix( c, vec3( 1.0 ), 0.6 ), spark, 0.0 );\n"
	"	}\n"
	"	if ( k==3 ) {\n"								// Brasao do Castelo: a shield, upright to the viewer (vSeed: the camera's turn)
	"		vec2 q = rot( p, vSeed ); q.x = abs( q.x );\n"
	"		float side = 0.5*sqrt( clamp( ( q.y + 0.72 )/1.0, 0.0, 1.0 ) );\n"	// narrows to the point below
	"		if ( q.y>0.28 ) side = 0.5;\n"
	"		float d = max( ( q.x - side )*0.8, q.y - 0.56 ); d = max( d, -0.72 - q.y );\n"
	"		float in_ = clamp( 0.5 - d/gPx, 0.0, 1.0 );\n"
	// the arms as if burnt into the stone: soft edges glowing gold, quartered, blue light welling up inside
	"		float edge = exp( -abs( d )*30.0 ) + 0.3*exp( -abs( d + 0.09 )*55.0 );\n"
	"		float keep = in_*0.75*max( exp( -q.x*42.0 ), exp( -abs( q.y - 0.12 )*42.0 ) );\n"
	"		float up = fbm( vec2( q.x*3.0 + 4.0, q.y*2.2 - t*0.35 ) );\n"
	"		vec4 o = lit( c, in_*( 0.16 + 0.42*up ), 0.35 ) + lit( mix( c, vec3( 1.0 ), 0.25 ), exp( -abs( r - 0.93 )*38.0 )*0.6, 0.2 );\n"
	"		return o + lit( vec3( 1.0, 0.76, 0.36 ), edge*0.85 + keep*0.6, 0.25 ) + lit( c, glow*0.35, 0.1 );\n"
	"	}\n"
	"	if ( k==4 ) {\n"								// Chama do Sobrevivente
	"		float a = atan( p.y, p.x ), n = 0.5 + 0.25*sin( a*5.0 + t*1.7 ) + 0.25*sin( a*9.0 - t*2.3 + r*8.0 );\n"
	"		return lit( c, smoothstep( 1.0, 0.35, r + n*0.18 )*0.85, 0.2 ) + lit( vec3( 1.0, 0.7, 0.3 ), glow*0.5, 0.0 );\n"
	"	}\n"
	"	if ( k==5 ) {\n"								// Brasa do Sobrevivente
	"		float a = fract( atan( p.y, p.x )/TAU*14.0 + t*0.45 );\n"
	"		return lit( c, ring( r, 0.8, 0.014 )*smoothstep( 0.0, 0.08, a )*smoothstep( 0.62, 0.54, a )*0.8, 0.4 ) + lit( c, glow*0.7, 0.1 );\n"
	"	}\n"
	"	if ( k==9 ) {\n"								// a boss: burnt ground, and what is under it glowing in the cracks. No circle, no signs
	"		float n = fbm( p*3.1 + vSeed ), m = fbm( p*6.3 + vSeed + 7.0 ), out_ = smoothstep( 1.0, 0.25, r + ( n - 0.5 )*0.7 );\n"
	"		float crack = exp( -abs( n - 0.5 )*34.0 ) + 0.55*exp( -abs( m - 0.5 )*26.0 );\n"
	"		float beat = 0.62 + 0.38*sin( t*1.7 - r*5.0 );\n"
	"		vec4 o = vec4( 0.0, 0.0, 0.0, 0.5*out_ );\n"
	"		return o + lit( mix( c, vec3( 1.0, 0.95, 0.85 ), 0.3*crack*beat ), crack*out_*beat*0.95, 0.0 ) + lit( c, glow*0.35, 0.1 );\n"
	"	}\n"
	"	float a = atan( p.y, p.x ), n = 0.5 + 0.5*sin( a*3.0 + r*7.0 - t*0.9 )*sin( a*2.0 - r*5.0 + t*0.6 );\n"		// Fulgor das Masmorras
	"	return lit( c, smoothstep( 1.0, 0.2, r )*( 0.35 + 0.5*n ), 0.25 ) + lit( c, ring( r, 0.86, 0.008 )*0.35, 0.2 );\n"
	"}\n"
		// what every floor has over its own drawing: drifting light, small marks round the rim, and with vE (how much the
	// aura has been strengthened, 0..1) waves running outwards and a ring of letters
	"vec4 floorMore( vec2 p, vec3 c, float e ) {\n"
	"	float r = length( p ), t = uTime, a = atan( p.y, p.x );\n"
	"	if ( r>=1.0 ) return vec4( 0.0 );\n"
	"	vec2 q = rot( p, r*2.2 - t*0.25 );\n"
	"	float n = fbm( q*3.2 + 5.0 ), edge = smoothstep( 1.0, 0.8, r );\n"
	"	vec4 o = lit( c, smoothstep( 0.42, 0.8, n )*edge*( 0.3 + 0.3*e ), 0.1 );\n"
	"	float tick = ln( abs( fract( a/TAU*48.0 + t*0.12 ) - 0.5 )*TAU/48.0*r, 0.006 )*ln( abs( r - 0.865 ), 0.022 );\n"
	"	o += lit( mix( c, vec3( 1.0 ), 0.35 ), tick*0.65, 0.5 );\n"
	"	if ( e>0.0 ) {\n"
	"		float w = fract( t*0.38 ), w2 = fract( t*0.38 + 0.5 );\n"
	"		float wave = exp( -abs( r - w )*26.0 )*( 1.0 - w ) + ( e>0.5 ? exp( -abs( r - w2 )*26.0 )*( 1.0 - w2 ) : 0.0 );\n"
	"		o += lit( mix( c, vec3( 1.0 ), 0.4 ), wave*( 0.35 + 0.6*e ), 0.05 );\n"
	"		if ( e>0.7 ) { vec2 k = rot( p, t*0.22 ); o += lit( mix( c, vec3( 1.0 ), 0.55 ), runes( k*1.24, r*1.24 )*0.95, 0.6 ) + lit( c, ring( r, 0.62, 0.007 )*0.8, 0.4 ); }\n"
	"	}\n"
	"	return o;\n"
	"}\n"
	"void main() {\n"
	"	vec2 p = vP; vec3 c = vC.rgb; float t = uTime, r = length( p );\n"
	"	gPx = max( max( length( dFdx( p ) ), length( dFdy( p ) ) ), 0.0001 );\n"
	"	vec4 o = vec4( 0.0 );\n"
	// the drawing lies on the ground as worn chalk and light do: lines not quite straight, thin in places, grainy, gone softly at the rim
	"	if ( vKind>=40 ) {\n"
	"		vec2 w = p + 0.02*vec2( fbm( p*5.0 + 1.0 ) - 0.5, fbm( p*5.0 + 9.0 ) - 0.5 );\n"
	"		o = floorDrawing( vKind - 40, w, c ); if ( vKind<49 ) o += floorMore( w, c, vE );\n"
	"		o *= mix( 0.3, 1.0, smoothstep( 0.3, 0.62, fbm( p*4.5 + vec2( t*0.07, 3.0 ) ) ) )*( 0.62 + 0.6*fbm( p*24.0 ) )*smoothstep( 1.0, 0.9, r );\n"
	"	}\n"
	"	else if ( vKind==0 ) { float g = max( 0.0, 1.0 - r ); o = lit( mix( c, vec3( 1.0, 0.97, 0.9 ), smoothstep( 0.55, 0.95, g ) ), g*g*1.5, 0.25 ); }\n"
	"	else if ( vKind==1 ) { float g = max( 0.0, 1.0 - r ), a = atan( p.x, p.y )/TAU*5.0;\n"		// a star as the eye sees one: a bright point with five thin rays
	"		float s = abs( sin( ( fract( a + 0.5 ) - 0.5 )*TAU/5.0 ) )*r, v = exp( -s/( 0.01 + 0.11*g*g ) )*g;\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.7*g ), v*1.3 + g*g*g*1.6, 0.15 ) + lit( c, g*g*0.5, 0.05 ); }\n"
	"	else if ( vKind==2 ) { float w = 0.34*sqrt( max( 0.0, 1.0 - p.y*p.y ) )*( 0.75 - 0.25*p.y );\n"
	"		float b = clamp( 0.5 + ( w - abs( p.x ) )/gPx, 0.0, 1.0 )*step( abs( p.y ), 0.98 ), g = max( 0.0, 1.0 - r );\n"
	"		o = lit( mix( c, vec3( 1.0, 0.97, 0.85 ), 0.6 )*( 0.72 + 0.28*smoothstep( 0.02, 0.08, abs( p.x ) ) ), b*0.95, 0.85 ) + lit( c, g*g*0.4, 0.0 ); }\n"
	"	else if ( vKind==3 ) {\n"						// a tongue of flame, its foot at the bottom
	"		float y = p.y*0.5 + 0.5, s = vSeed;\n"
	"		float x = p.x + ( fbm( vec2( s*3.0 + p.x*0.6, y*1.6 - t*1.5 ) ) - 0.5 )*1.7*y;\n"
	"		float n = fbm( vec2( x*1.7 + s*9.1, y*2.3 - t*2.2 ) );\n"
	"		float b = ( 1.0 - y )*1.25 + n*0.95 - 0.62 - x*x*( 0.75 + y*1.5 );\n"
	"		b = smoothstep( 0.0, 0.55, b )*smoothstep( 0.04, 0.42, y + 0.1 - x*x*0.3 )*smoothstep( 1.0, 0.75, abs( p.x ) );\n"
	"		o = lit( mix( c, vec3( 1.0, 0.95, 0.68 ), b*b*( 1.0 - y*0.8 ) ), b*( 1.0 - y*0.5 ), 0.15 ); }\n"
	"	else if ( vKind==4 ) o = lit( c, clamp( ( 1.0 - abs( p.x ) )/max( gPx, 0.4 ), 0.0, 1.0 ), 0.9 );\n"
	"	else if ( vKind==5 ) { vec2 q = p/vec2( 0.42, 0.82 ); float d = abs( q.x ) + abs( q.y ) - 1.0, g = max( 0.0, 1.0 - r );\n"
	"		float sh = ( p.x>0.0 ? 1.0 : 0.55 )*( p.y>0.0 ? 1.0 : 0.8 );\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.35 )*sh, clamp( 0.5 - d*0.4/gPx, 0.0, 1.0 ), 0.9 ) + lit( c, g*g*0.7, 0.1 ); }\n"
	"	else if ( vKind==6 ) {\n"						// cloth, held at the left
	"		float u = p.x*0.5 + 0.5, w = sin( t*4.0 + vSeed - u*4.0 )*0.16*u, y = p.y - w;\n"
	"		float d = max( abs( y ) - 0.74, ( u - 0.98 ) + 0.3*( 1.0 - abs( y )/0.74 ) );\n"
	"		float b = clamp( 0.5 - d/gPx, 0.0, 1.0 );\n"
	"		vec3 k = mix( c, vec3( 1.0, 0.87, 0.52 ), max( ln( abs( abs( y ) - 0.62 ), 0.05 ), 0.0 ) );\n"
	"		float fold = 0.72 + 0.42*cos( t*4.0 + vSeed - u*7.0 )*( 0.35 + u*0.65 );\n"
	"		k *= fold*( 0.7 + 0.6*fbm( vec2( u*5.0 + vSeed, y*4.0 ) ) );\n"		// worn cloth, and its end going up in light
	"		o = lit( k, b*smoothstep( 1.02, 0.35, u + 0.35*fbm( vec2( u*6.0 - t, y*5.0 + vSeed ) ) - 0.1 )*0.95, 0.8 ); }\n"
	"	else if ( vKind==7 ) {\n"
	"		float x = abs( p.x ), top = x<0.33 ? mix( 0.62, 0.02, x/0.33 ) : mix( 0.02, 0.42, ( x - 0.33 )/0.42 );\n"
	"		float d = max( max( x - 0.75 + 0.1*( 0.42 - p.y ), p.y - top ), -0.48 - 0.12*( 1.0 - x*x*1.7 ) - p.y );\n"
	"		float g = max( 0.0, 1.0 - r );\n"
	"		o = lit( mix( vec3( 1.0, 0.96, 0.86 ), c*0.75, max( ln( abs( p.y + 0.3 ), 0.05 ), smoothstep( -0.16, -0.05, d ) ) ), clamp( 0.5 - d*0.7/gPx, 0.0, 1.0 ), 0.9 ) + lit( c, g*g*0.8, 0.0 ); }\n"
	"	else if ( vKind==8 ) { float g = max( 0.0, 1.0 - r ); o = lit( c, g*g, 0.35 ); }\n"
	"	else if ( vKind==9 ) { float y = p.y*0.5 + 0.5; o = lit( c, ( 1.0 - p.x*p.x )*( 1.0 - y )*smoothstep( 0.0, 0.06, y ), 0.05 ); }\n"
	"	else if ( vKind==10 ) {\n"						// a thin bolt, jumping to a new shape several times a second
	"		float y = ( p.y*0.5 + 0.5 )*7.0, i = floor( y ), a = hash( i + vSeed ) - 0.5, b = hash( i + 1.0 + vSeed ) - 0.5;\n"
	"		float d = abs( p.x - mix( a, b, fract( y ) )*1.5 );\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.45 ), ( ln( d, 0.06 ) + 0.3*exp( -d*7.0 ) )*smoothstep( 1.0, 0.7, abs( p.y ) )*smoothstep( 1.0, 0.6, abs( p.x ) ), 0.2 ); }\n"
	// pieces of the wings: v runs from the root (0) to the tip (1); vSeed: a number for the piece plus how light its tip is (0..0.99);
	// vE: how much the wings have been strengthened (0..1), light flowing along them
	"	else if ( vKind>=11 && vKind<=16 ) {\n"
	"		float v = p.y*0.5 + 0.5, x = p.x, ax = abs( p.x ), id = floor( vSeed ), s = vSeed - id, w; vec3 k; float a = 1.0, body = 1.0;\n"
	"		float under = id>99.5 ? smoothstep( -0.6, 0.3, v ) : smoothstep( 0.08, 0.5, v );\n"		// darker where the row above lies on it
	"		vec3 hot = mix( c/max( max( c.r, c.g ), max( c.b, 0.01 ) ), vec3( 1.0 ), 0.4 );\n"
	"		if ( vKind==11 || vKind==16 ) {\n"			// a feather
	"			float cell = v*11.0 + ax*1.3, split = step( 0.7, hash( floor( cell ) + id*7.0 + ( x>0.0 ? 3.0 : 50.0 ) ) );\n"
	"			w = 0.94*sqrt( smoothstep( 0.0, 0.35, v )*0.9 + 0.1 )*sqrt( max( 0.0, 1.0 - pow( smoothstep( 0.6, 1.0, v ), 2.2 ) ) );\n"
	"			w *= 1.0 - 0.17*split*fract( cell )*smoothstep( 0.2, 0.5, v );\n"		// barbs that have come apart
	"			k = mix( c*0.72, mix( c, vec3( 1.0, 0.96, 0.88 ), s*0.55 ), smoothstep( 0.1, 0.8, v ) ); k *= 1.0 - 0.3*smoothstep( 0.78, 1.0, v );\n"
	"			k *= 0.84 + 0.3*noise( vec2( ( v*26.0 - ax*6.5 ), id + 9.0*step( 0.0, x ) ), 512.0 );\n"
	"			k *= x>0.0 ? 1.06 : 0.86;\n"						// the two vanes catch the light differently
	"			k += c*0.16*exp( -pow( ( x - 0.4 )*3.6, 2.0 ) )*under;\n"
	"			k *= mix( 0.3, 1.0, under )*mix( 0.45, 1.0, smoothstep( 0.0, 0.3, w - ax ) );\n"
	"			k = mix( k, mix( c, vec3( 0.9, 0.82, 0.68 ), 0.5 ), ln( ax, 0.05*( 1.2 - v ) )*0.5 );\n"
	"			k = paint( k, vec2( x*1.3 + id*2.3, v*7.0 ) )*1.12;\n"
	"			if ( vKind==16 ) {\n"						// with an eye near the tip, as a peacock's
	"				float e = length( vec2( x*0.8, ( v - 0.84 )*8.0 ) );\n"
	"				k = mix( k, vec3( 1.0, 0.86, 0.3 ), smoothstep( 0.95, 0.85, e ) ); k = mix( k, vec3( 0.85, 0.08, 0.05 ), smoothstep( 0.66, 0.58, e ) ); k = mix( k, vec3( 1.0, 0.98, 0.8 ), smoothstep( 0.3, 0.2, e ) );\n"
	"			}\n"
	"		} else if ( vKind==12 ) {\n"						// a leaf, its edge toothed
	"			w = 0.95*pow( max( 0.0, sin( 3.14159*pow( v, 0.75 ) ) ), 0.75 ); w *= 0.9 + 0.1*fract( v*9.0 );\n"
	"			k = mix( c*0.6, mix( c, vec3( 1.0, 0.95, 0.45 ), s ), v );\n"
	"			float rib = abs( fract( v*7.0 - ax*1.4 ) - 0.5 );\n"
	"			k *= 0.8 + 0.28*smoothstep( 0.0, 0.5, rib ); k += c*0.18*fbm( vec2( x*3.0 + id, v*9.0 ) );\n"
	"			k = mix( k, mix( c, vec3( 0.86, 0.9, 0.55 ), 0.6 ), max( ln( ax, 0.055 )*0.6, ln( ( 0.5 - rib )*0.14, 0.012 )*0.35 ) );\n"
	"			k *= mix( 0.32, 1.0, under )*mix( 0.5, 1.0, smoothstep( 0.0, 0.2, w - ax ) )*( x>0.0 ? 1.05 : 0.82 );\n"
	"			k = mix( k, vec3( 0.5, 0.3, 0.1 ), 0.55*smoothstep( 0.62, 0.8, fbm( vec2( x*1.4 + id*4.1, v*3.0 ) ) + 0.12*v ) ); k = paint( k, vec2( x*1.6 + id*2.3, v*6.0 ) )*1.1;\n"
	"		} else if ( vKind==13 ) {\n"						// a splinter of crystal, cut in facets
	"			w = v<0.2 ? v/0.2 : ( 1.0 - v )/0.8; w *= 0.95; float f = x/max( w, 0.02 );\n"
	"			float face = f<-0.35 ? 0.3 : f<0.12 ? 0.58 : f<0.6 ? 0.98 : 0.46; face *= v<0.2 + 0.1*f ? 0.75 : 1.0;\n"
	"			k = mix( c, vec3( 1.0 ), 0.18*s + 0.12*v )*face; k = paint( k, vec2( f*1.2 + id*3.7, v*5.0 ) )*1.25*mix( 0.5, 1.0, under );\n"
	"			k += hot*0.16*fbm( vec2( f*2.0 + id*3.0, v*6.0 ) );\n"
	"			k += hot*0.5*exp( -pow( ( fract( t*0.22 + id*0.17 ) - v + f*0.06 )*10.0, 2.0 ) );\n"		// a gleam running along it
	"			k = mix( k, vec3( 1.0 ), max( ln( abs( f - 0.12 )*w, 0.03 )*0.32, ln( w - ax, 0.05 )*0.28 ) ); a = 0.93;\n"
	"		} else if ( vKind==14 ) {\n"					// a feather of fire
	"			x += ( fbm( vec2( id*2.7, v*2.6 - t*1.8 ) ) - 0.5 )*1.1*v; ax = abs( x );\n"
	"			float n = fbm( vec2( x*1.6 + id*5.3, v*4.2 - t*2.4 ) );\n"
	"			w = 0.95*sqrt( smoothstep( 0.0, 0.3, v ) + 0.06 )*sqrt( max( 0.0, 1.0 - v ) );\n"
	"			float h = clamp( ( w - ax )*1.7 + n*0.9 - 0.36 - v*0.22, 0.0, 1.0 );\n"
	"			k = mix( c*0.6, mix( c, vec3( 1.0, 0.62, 0.12 ), 0.65 ), smoothstep( 0.2, 0.85, h ) ); k = mix( k, vec3( 1.0, 0.93, 0.6 ), smoothstep( 0.72, 1.05, h )*( 1.0 - v ) );\n"
	"			a = smoothstep( 0.02, 0.4, h ); w = 1.0; ax = 0.0; body = 0.3;\n"
	"		} else {\n"									// a tongue of water, foam at its edge
	"			x += sin( v*6.0 - t*2.6 + id )*0.2*v; ax = abs( x );\n"
	"			w = 0.9*sqrt( smoothstep( 0.0, 0.3, v ) + 0.05 )*pow( max( 0.0, 1.0 - v ), 0.42 );\n"
	"			float n = fbm( vec2( x*2.2 + id*3.1, v*5.0 - t*1.5 ) ), lines = smoothstep( 0.1, 0.0, abs( n - 0.5 ) );\n"
	"			k = mix( c*0.45, c, smoothstep( 0.0, 0.8, v ) ) + hot*lines*0.4;\n"
	"			float foam = smoothstep( 0.3, 0.02, w - ax + ( n - 0.5 )*0.35 )*smoothstep( 0.25, 0.7, v );\n"
	"			k = paint( k, vec2( x + id, v*4.0 ) )*1.15; k = mix( k, vec3( 0.8, 0.92, 0.93 ), max( foam*0.6, smoothstep( 0.72, 1.0, v )*0.35 ) );\n"
	"			k *= mix( 0.55, 1.0, under ); a = 0.86;\n"
	"		}\n"
	"		float in_ = clamp( 0.5 + ( w - ax )/gPx, 0.0, 1.0 );\n"
	"		o = lit( min( k*( 1.0 + 0.18*vE ), vec3( 1.0 ) ), a*in_, body );\n"
	"		if ( vE>0.0 ) {\n"
	"			float flow = exp( -pow( ( fract( v*0.8 - t*0.42 + id*0.11 ) - 0.5 )*4.5, 2.0 ) );\n"
	"			o += lit( hot, a*in_*vE*( 0.55*pow( v, 3.0 ) + flow*( 0.18 + 0.75*ln( ax, 0.1 ) + 0.45*smoothstep( 0.22, 0.0, w - ax ) ) ), 0.0 );\n"
	"		}\n"
	"	}\n"
	"	else if ( vKind==27 ) {\n"						// a long smooth blade, rounded at the tip: polished metal, or hard light
	"		float v = p.y*0.5 + 0.5, x = p.x, ax = abs( x ), id = floor( vSeed ), s = vSeed - id;\n"
	"		float w = 0.93*sqrt( smoothstep( 0.0, 0.45, v )*0.85 + 0.15 )*sqrt( max( 0.0, 1.0 - pow( smoothstep( 0.55, 1.0, v ), 2.0 ) ) );\n"
	"		vec3 hot = mix( c/max( max( c.r, c.g ), max( c.b, 0.01 ) ), vec3( 1.0 ), 0.55 );\n"
	"		vec3 k = c*( x>0.0 ? 1.08 : 0.72 )*( 0.66 + 0.5*v ); k = mix( k, hot, s*smoothstep( 0.45, 1.0, v ) );\n"
	"		k += hot*0.5*exp( -pow( ( x - 0.28*w )*7.0, 2.0 ) )*smoothstep( 0.1, 0.4, v );\n"		// the ridge catching the light
	"		k += hot*0.6*exp( -pow( ( fract( t*0.2 + id*0.13 ) - v + x*0.12 )*11.0, 2.0 ) );\n"
	"		k = paint( k, vec2( x*1.2 + id*2.9, v*4.0 ) )*1.22; k = mix( k, c*0.3, smoothstep( 0.13, 0.02, w - ax ) );\n"
	"		float in_ = clamp( 0.5 + ( w - ax )/gPx, 0.0, 1.0 );\n"
	"		o = lit( min( k*( 1.0 + 0.18*vE ), vec3( 1.0 ) ), in_*0.97, 0.7 ) + lit( hot, in_*vE*0.4*pow( v, 3.0 ), 0.0 ); }\n"
	"	else if ( vKind==17 ) {\n"						// the skin between two fingers of a wing: x across (-1..1), y from the wrist (0) to the hollow edge
	"		float q = p.x, e = 1.0 - 0.26*( 1.0 - q*q ) - p.y, y = p.y;\n"
	"		vec3 hot = mix( c/max( max( c.r, c.g ), max( c.b, 0.01 ) ), vec3( 1.0 ), 0.3 );\n"
	"		vec2 g = vec2( q*y*2.6 + vSeed*4.0, y*4.0 ); float n = fbm( g*1.6 ), vein = smoothstep( 0.05, 0.0, abs( fbm( g ) - 0.5 ) )*smoothstep( 0.1, 0.4, y );\n"
	"		vec3 k = c*( 0.34 + 0.72*y )*( 0.7 + 0.6*n )*( 0.72 + 0.28*abs( q ) );\n"
	"		k = mix( k, k*0.5, vein*0.7 ); k += c*0.3*smoothstep( 0.22, 0.0, e ); k = paint( k, vec2( q*y*3.0 + vSeed*3.0, y*5.0 ) )*1.2; k = mix( k, k*0.55, smoothstep( 0.035, 0.0, e ) );\n"
	"		k += hot*vE*( vein*( 0.5 + 0.5*sin( t*2.2 - y*6.0 ) )*0.9 + 0.5*smoothstep( 0.12, 0.0, e ) );\n"
	"		o = lit( min( k, vec3( 1.0 ) ), clamp( 0.5 + e/gPx, 0.0, 1.0 )*0.93, 1.0 ); }\n"
	"	else if ( vKind==18 ) {\n"						// a bone or a claw, thinner to the tip
	"		float v = p.y*0.5 + 0.5, w = mix( 1.0, 0.18, pow( v, 1.3 ) ), f = p.x/w;\n"
	"		vec3 k = c*( 0.3 + 0.75*sqrt( max( 0.0, 1.0 - pow( f - 0.25, 2.0 ) ) ) ) + c*0.35*exp( -pow( ( f - 0.3 )*4.0, 2.0 ) ); k = paint( k, vec2( f, v*9.0 ) )*1.15;\n"
	"		o = lit( min( k, vec3( 1.0 ) ), clamp( 0.5 + ( w - abs( p.x ) )/gPx, 0.0, 1.0 ), 1.0 ) + lit( c, vE*0.35*( 1.0 - abs( p.x ) ), 0.0 ); }\n"
	"	else if ( vKind==19 || vKind==20 ) {\n"		// a butterfly's wing, upper and lower: x out of the body (0..1), y -1..1 round its root
	"		float x = p.x*0.5 + 0.5, a = atan( p.y, x + 0.02 ), d = length( vec2( x, p.y ) ), R;\n"
	"		if ( vKind==19 ) R = 0.98*pow( max( 0.0, sin( clamp( ( a + 0.42 )/1.72, 0.0, 1.0 )*3.14159 ) ), 0.36 )*( 1.0 - 0.17*pow( sin( ( a - 0.1 )*2.4 ), 2.0 ) );\n"
	"		else R = 0.9*pow( max( 0.0, sin( clamp( ( a + 1.5 )/1.86, 0.0, 1.0 )*3.14159 ) ), 0.42 )*( 0.86 + 0.14*cos( a*9.0 + 1.0 ) ) + 0.22*exp( -pow( ( a + 1.02 )*8.0, 2.0 ) );\n"
	"		float e = R - d, rel = d/max( R, 0.01 );\n"
	"		vec3 hot = mix( c, vec3( 1.0 ), 0.65 ), far = vec3( c.r*0.42, c.g*0.55 + 0.05, min( 1.0, c.b*1.25 ) );\n"
	"		vec3 k = mix( hot, c, smoothstep( 0.1, 0.55, rel ) ); k = mix( k, far, smoothstep( 0.5, 0.82, rel ) );\n"
	"		k *= 0.85 + 0.25*fbm( vec2( a*5.0, d*7.0 ) );\n"
	"		float vein = ln( abs( fract( a*3.4 + 0.12*sin( d*5.0 ) ) - 0.5 )/3.4*d, 0.008 )*smoothstep( 0.1, 0.25, rel );\n"
	"		float rim = smoothstep( 0.1, 0.075, e );\n"
	"		k = mix( k, far*0.18, max( vein*0.75, rim ) );\n"
	"		k = paint( k, vec2( x*5.0, p.y*5.0 ) )*1.15;\n"
	"		vec2 dq = vec2( fract( a*8.0 ) - 0.5, ( e - 0.045 )*24.0 ); k = mix( k, vec3( 0.86, 0.82, 0.74 ), 0.8*smoothstep( 0.36, 0.2, length( vec2( dq.x*1.2, dq.y*0.6 ) ) ) );\n"	// pearls along the rim
	"		vec2 eye = vKind==19 ? vec2( 0.52, 0.42 ) : vec2( 0.36, -0.36 ); float m = length( vec2( x, p.y ) - eye );\n"
	"		k = mix( k, far*0.2, 0.8*smoothstep( 0.14, 0.08, m ) ); k = mix( k, c, 0.75*smoothstep( 0.075, 0.04, m ) );\n"
	"		float sh = sin( d*9.0 - t*1.6 + a*2.0 )*0.5 + 0.5; k += hot*0.14*sh;\n"
	"		o = lit( min( k, vec3( 1.0 ) ), clamp( 0.5 + e/gPx, 0.0, 1.0 )*0.9, 0.95 );\n"
	"		o += lit( hot, vE*clamp( 0.5 + e/gPx, 0.0, 1.0 )*( vein*0.9*sh + 0.3*rim + 0.16*sh ), 0.0 ); }\n"
	"	else if ( vKind==21 ) {\n"						// the ring behind strengthened wings
	"		float a = atan( p.y, p.x ), g = exp( -abs( r - 0.74 )*9.0 )*smoothstep( 1.0, 0.85, r );\n"
	"		vec2 q = rot( p, t*0.5 ), i = rot( p, -t*0.35 );\n"
	"		float ray = pow( max( 0.0, cos( a*12.0 + t*0.8 ) ), 14.0 )*smoothstep( 0.76, 0.8, r )*smoothstep( 1.0, 0.8, r );\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.5 ), ln( abs( r - 0.74 ), 0.012 ) + ln( abs( r - 0.6 ), 0.007 )*0.8 + runes( q*1.28, r*1.28 )*0.9 + ray*0.7, 0.5 );\n"
	"		o += lit( c, g*0.55 + poly( i, 6, 2.0, 0.6, 0.006 )*0.6, 0.0 ); }\n"
	"	else if ( vKind==22 ) {\n"						// a curtain of light standing round the feet: x once round (0..1), y up (0..1)
	"		float y = p.y, u = p.x, m = noise( vec2( u*22.0, y*1.3 - t*0.9 + vSeed ), 22.0 ), f = noise( vec2( u*46.0, y*0.5 - t*0.35 ), 46.0 );\n"
	"		float b = smoothstep( 0.35, 1.0, m*0.65 + f*0.5 )*pow( 1.0 - y, 1.6 ) + 0.5*pow( 1.0 - y, 7.0 );\n"
	"		o = lit( mix( c, vec3( 1.0 ), b*0.45 ), b*( 0.8 + 0.4*vE ), 0.05 ); }\n"
	"	else if ( vKind==23 ) {\n"						// a ribbon of light flying round the body: x across, y from its head (0) to its end (1)
	"		float y = p.y, w = sin( min( 1.0, y*7.0 )*1.5708 )*( 1.0 - y ), d = abs( p.x );\n"
	"		float b = smoothstep( w, w*0.2, d )*( 1.0 - y );\n"
	"		o = lit( mix( c, vec3( 1.0 ), smoothstep( w*0.55, 0.0, d )*( 1.0 - y*0.7 ) ), b, 0.12 ); }\n"
	"	else if ( vKind==24 ) {\n"						// a small heart of light, brighter at one shoulder
	"		vec2 q = vec2( abs( p.x ), p.y*0.92 + 0.42 )*0.86;\n"
	"		float d = q.x + q.y>1.0 ? length( q - vec2( 0.25, 0.75 ) ) - 0.35355 : sqrt( min( dot( q - vec2( 0.0, 1.0 ), q - vec2( 0.0, 1.0 ) ), dot( q - 0.5*max( q.x + q.y, 0.0 ), q - 0.5*max( q.x + q.y, 0.0 ) ) ) )*sign( q.x - q.y );\n"
	"		float in_ = clamp( 0.5 - d/gPx, 0.0, 1.0 ), n = fbm( p*2.2 + vSeed );\n"
	"		vec3 k = c*( 0.62 + 0.5*n )*( 0.8 + 0.3*p.y ) + vec3( 0.55, 0.5, 0.45 )*exp( -dot( p - vec2( -0.36, 0.3 ), p - vec2( -0.36, 0.3 ) )*16.0 );\n"
	"		o = lit( min( k, vec3( 1.0 ) ), in_*0.92, 0.45 ) + lit( c, 0.5*exp( -max( d, 0.0 )*9.0 )*smoothstep( 1.0, 0.7, r ), 0.0 ); }\n"
	"	else if ( vKind==25 ) {\n"						// a rose petal, notched at the top, paler at its root
	"		float v = p.y*0.5 + 0.5, w = 0.9*sqrt( max( 0.0, sin( 3.14159*pow( v, 0.8 )*0.97 + 0.06 ) ) )*( 0.45 + 0.55*v ), ax = abs( p.x );\n"
	"		float top = 0.94 - 0.16*exp( -ax*7.0 ) - v, e = min( w - ax, top*1.4 );\n"
	"		vec3 k = mix( mix( c, vec3( 1.0, 0.95, 0.86 ), 0.6 ), c, smoothstep( 0.05, 0.6, v ) );\n"
	"		k *= 0.76 + 0.34*smoothstep( -0.7, 0.6, p.x + 0.4*v ); k *= 1.0 - 0.16*smoothstep( 0.1, 0.0, abs( fract( ax*3.2 + v*0.5 ) - 0.5 ) - 0.1 );\n"
	"		o = lit( min( paint( k, p*1.4 + vSeed )*1.25, vec3( 1.0 ) ), clamp( 0.5 + e/gPx, 0.0, 1.0 )*0.95, 0.85 ); }\n"
	"	else if ( vKind==26 ) {\n"						// the thread between a couple: x across, y from one (0) to the other (1); light runs both ways
	"		float y = p.y, ends = smoothstep( 0.0, 0.14, y )*smoothstep( 1.0, 0.86, y );\n"
	"		float x = p.x + 0.5*( fbm( vec2( y*vSeed*0.09 - t*0.5, 2.0 ) ) - 0.5 ), x2 = p.x - 0.6*( fbm( vec2( y*vSeed*0.07 + t*0.4, 9.0 ) ) - 0.5 );\n"
	"		float run = pow( 0.5 + 0.5*sin( y*9.0 - t*2.2 ), 5.0 ) + pow( 0.5 + 0.5*sin( y*7.0 + t*1.8 ), 5.0 );\n"
	"		float b = exp( -abs( x )*11.0 )*( 0.55 + 0.6*run ) + exp( -abs( x2 )*15.0 )*0.4 + 0.16*exp( -p.x*p.x*6.0 );\n"
	"		o = lit( mix( c, vec3( 1.0, 0.95, 0.88 ), 0.55*exp( -abs( x )*20.0 ) ), b*ends*smoothstep( 1.0, 0.6, abs( p.x ) ), 0.05 ); }\n"
	"	o *= vC.a;\n"
	"	float haze = 1.0 - exp( -max( length( vR ) - 400.0, 0.0 )*uFog.a );\n"		// as the map and the characters (ptgfx_device.cpp)
	"	o.rgb = mix( o.rgb, uFog.rgb*o.a, haze );\n"
	"	if ( max( max( o.r, o.g ), max( o.b, o.a ) )<0.004 ) discard;\n"
	"	oColor = o;\n"
	"}\n";

static GLuint s_Prog, s_VAO, s_VBO;
static GLint s_uRot, s_uProj, s_uZQ, s_uScreen, s_uTime, s_uTint, s_uFog;

static BOOL Init()
{
	static int s_nState = 0;			// 0: not asked, 1: being built, 2: ready, -1: failed
	if ( s_nState==0 ) {
		const char *attribs[] = { "aP", "aV", "aC", "aL" };
		s_Prog = PtGfx_StartProgram( s_AuraVS, s_AuraFS, attribs, 4 );
		s_nState = 1;
	}
	if ( s_nState!=1 ) return s_nState==2;
	int state = PtGfx_ProgramState( s_Prog );
	if ( !state ) return FALSE;			// not yet: nothing drawn meanwhile, the game goes on
	if ( state<0 ) { s_nState = -1; PtGL_Log( "auras: shader failed, none drawn" ); return FALSE; }
	s_nState = 2;
	s_uRot = glGetUniformLocation( s_Prog, "uRot" );
	s_uProj = glGetUniformLocation( s_Prog, "uProj" );
	s_uZQ = glGetUniformLocation( s_Prog, "uZQ" );
	s_uScreen = glGetUniformLocation( s_Prog, "uScreen" );
	s_uTime = glGetUniformLocation( s_Prog, "uTime" );
	s_uTint = glGetUniformLocation( s_Prog, "uTint" );
	s_uFog = glGetUniformLocation( s_Prog, "uFog" );
	glGenVertexArrays( 1, &s_VAO );
	glGenBuffers( 1, &s_VBO );
	PtGL_Log( "auras: ready" );
	return TRUE;
}
// Asked for when the game opens (Winmain.cpp SetGameMode). Direct3D takes most of a minute to build this shader the
// first time on a common Windows computer, and waiting for it froze the browser after the login: it is built beside
// the game now, and auras and wings appear when it is ready
void PtGfx_AuraPrepare() { if ( g_PtGL.bContext ) Init(); }

// ---- the quads ----
struct V3 { float x, y, z; };
struct AuVertex { V3 p; float e; float u, v, kind, seed, r, g, b, a, l[3]; };
#define AU_VERTS	( 6*9000 )
static AuVertex s_Verts[AU_VERTS];
static int s_nVerts;
static float s_Glow;			// of the pieces being made (vE in the shader)
static float s_Light[3] = { 1, 1, 1 };		// falling on them

static V3 Vec( float x, float y, float z ) { V3 v = { x, y, z }; return v; }
static V3 Add( const V3 &a, const V3 &b ) { return Vec( a.x+b.x, a.y+b.y, a.z+b.z ); }
static V3 Mul( const V3 &a, float k ) { return Vec( a.x*k, a.y*k, a.z*k ); }
static float Rnd( int i, int k ) { float s = sinf( i*127.1f + k*311.7f )*4375.85f; return s - floorf( s ); }

static void Vertex( const V3 &p, float u, float v, int kind, float seed, const float *col, float a )
{
	AuVertex &o = s_Verts[s_nVerts++];
	o.p = p; o.e = s_Glow; o.l[0] = s_Light[0]; o.l[1] = s_Light[1]; o.l[2] = s_Light[2]; o.u = u; o.v = v; o.kind = (float)kind; o.seed = seed;
	o.r = col[0]; o.g = col[1]; o.b = col[2]; o.a = a;
}

// centre c, half sides x and y
static void Quad( const V3 &c, const V3 &x, const V3 &y, int kind, const float *col, float a, float seed = 0 )
{
	if ( a<=0.004f || s_nVerts+6>AU_VERTS ) return;
	static const float k[6][2] = { {-1,-1}, {1,-1}, {1,1}, {-1,-1}, {1,1}, {-1,1} };
	for ( int i=0; i<6; i++ ) Vertex( Add( c, Add( Mul( x, k[i][0] ), Mul( y, k[i][1] ) ) ), k[i][0], k[i][1], kind, seed, col, a );
}

// Everything about the aura being built, in its own frame: feet at Foot, S = 1 for a player's height
static struct {
	V3		Foot, Right, Up;		// Right, Up: of the camera (quads facing the viewer)
	float	S, H, T, Alpha, Wide;
	BOOL	bLight;
} A;

static int N( int n ) { return A.bLight ? ( n*2 + 4 )/5 : n; }		// the light version: 2 in 5
static V3 At( float ang, float r, float h ) { return Add( A.Foot, Vec( cosf( ang )*r*A.S*A.Wide, h*A.S, sinf( ang )*r*A.S*A.Wide ) ); }
static void Face( const V3 &c, float w, float h, int kind, const float *col, float a, float seed = 0 )
{
	Quad( c, Mul( A.Right, w*A.S ), Mul( A.Up, h*A.S ), kind, col, a*A.Alpha, seed );
}
static void FaceTurned( const V3 &c, float w, float h, float turn, int kind, const float *col, float a )
{
	float s = sinf( turn ), k = cosf( turn );
	V3 x = Add( Mul( A.Right, k ), Mul( A.Up, s ) ), y = Add( Mul( A.Right, -s ), Mul( A.Up, k ) );
	Quad( c, Mul( x, w*A.S ), Mul( y, h*A.S ), kind, col, a*A.Alpha );
}
// standing upright in the world, facing the viewer; c: the foot
static void Stand( const V3 &c, float w, float h, int kind, const float *col, float a, float seed = 0 )
{
	float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
	V3 x = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right;
	Quad( Add( c, Vec( 0, h*A.S, 0 ) ), Mul( x, w*A.S ), Vec( 0, h*A.S, 0 ), kind, col, a*A.Alpha, seed );
}

// n things rising round the body: speed, distance from it, height reached, half size
static void Rise( int n, float speed, float r, float h, float size, int kind, const float *col, float a, float pinch = 0, float spin = 0 )
{
	n = N( n );
	for ( int i=0; i<n; i++ ) {
		float p = A.T*speed*( 0.6f + 0.8f*Rnd( i, 1 ) ) + Rnd( i, 2 ); p -= floorf( p );
		float ang = Rnd( i, 3 )*6.2832f + A.T*spin + sinf( A.T*1.3f + i )*0.12f;
		V3 c = At( ang, r*( 0.55f + 0.45f*Rnd( i, 4 ) )*( 1 - pinch*p ), 1.5f + p*h );
		float k = size*( 0.7f + 0.6f*Rnd( i, 6 ) ), f = sinf( p*3.1416f )*a;
		if ( kind==FX_FEATHER ) FaceTurned( c, k, k, sinf( A.T*1.5f + i )*0.8f - 0.5f, kind, col, f );
		else Face( c, k, k, kind, col, f );
	}
}

static void Flames( int n, float r, float h, const float *col, float a, float seed )
{
	n = N( n );
	for ( int i=0; i<n; i++ )
		Stand( At( 6.2832f*i/n + seed, r, -1.5f ), A.bLight ? 9.5f : 7.0f, h*0.5f*( 0.75f + 0.5f*Rnd( i, 5 ) ), FX_FLAME, col, a, seed + i*1.37f );
}

// The four gods, as godColor in the shader: Migal, Midranda, Muspell, Ramiel
static const float s_God[4][3] = { { 1, 0.26f, 0.12f }, { 0.3f, 0.42f, 1 }, { 0.55f, 0.88f, 1 }, { 0.2f, 0.95f, 0.5f } };

// A curtain of light standing round the feet; col NULL: in the four gods' colours, turning
static void Curtain( float r, float h, const float *col, float a, float seed )
{
	const int n = A.bLight ? 12 : 24;
	a *= A.Alpha;
	if ( a<=0.004f || s_nVerts+6*n>AU_VERTS ) return;
	static const int k[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
	for ( int i=0; i<n; i++ )
		for ( int j=0; j<6; j++ ) {
			float u = (float)( i + k[j][0] )/n, y = (float)k[j][1];
			float mix[3];
			if ( !col ) {
				float g = u*4; int c = (int)g; g -= c;
				for ( int m=0; m<3; m++ ) mix[m] = s_God[c&3][m]*( 1-g ) + s_God[( c+1 )&3][m]*g;
			}
			Vertex( At( u*6.2832f + ( col ? 0 : A.T*0.16f ), r*( 1 + 0.12f*y ), y*h - 1 ), u, y, FX_CURTAIN, seed, col ? col : mix, a );
		}
}

// n ribbons of light flying round the body, climbing from h0 to h1 and back
static void Ribbons( int n, float r, float h0, float h1, float width, float speed, const float *col, float a )
{
	const int segs = A.bLight ? 10 : 26;
	a *= A.Alpha;
	for ( int i=0; i<n; i++ ) {
		if ( a<=0.004f || s_nVerts+6*segs>AU_VERTS ) return;
		V3 p0 = A.Foot, p1; float w = width*A.S;
		for ( int s=0; s<=segs; s++ ) {
			float y = (float)s/segs, at = A.T*speed + i*6.2832f/n - y*3.0f;
			p1 = At( at, r*( 1 + 0.1f*sinf( at*0.7f + i ) ), h0 + ( h1-h0 )*( 0.5f - 0.5f*cosf( at*0.61f + i*1.9f ) ) );
			if ( s ) {
				float y0 = (float)( s-1 )/segs;
				V3 up = Vec( 0, w, 0 ), dn = Vec( 0, -w, 0 );
				Vertex( Add( p0, dn ), -1, y0, FX_RIBBON, 0, col, a ); Vertex( Add( p0, up ), 1, y0, FX_RIBBON, 0, col, a ); Vertex( Add( p1, up ), 1, y, FX_RIBBON, 0, col, a );
				Vertex( Add( p0, dn ), -1, y0, FX_RIBBON, 0, col, a ); Vertex( Add( p1, up ), 1, y, FX_RIBBON, 0, col, a ); Vertex( Add( p1, dn ), -1, y, FX_RIBBON, 0, col, a );
			}
			p0 = p1;
		}
	}
}

// The drawing on the ground, following its slope: Heights (AURA_GRID points a side) is relative to the feet
static void Ground( const PtAura *w, float half, const float *col, float seed )
{
	const int G = PTAURA_GRID;
	half *= A.S*A.Wide*( 1 + 0.03f*w->AuraLevel );
	if ( s_nVerts+6*(G-1)*(G-1)>AU_VERTS ) return;
	static const int k[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
	for ( int iz=0; iz<G-1; iz++ )
		for ( int ix=0; ix<G-1; ix++ )
			for ( int i=0; i<6; i++ ) {
				int x = ix + k[i][0], z = iz + k[i][1];
				float u = x*2.0f/(G-1) - 1, v = z*2.0f/(G-1) - 1;
				Vertex( Add( A.Foot, Vec( u*half, w->Heights[z*G + x] + 0.6f, v*half ) ), u, v, FX_FLOOR + w->Kind, seed, col, A.Alpha );
			}
}

static const float s_ClassColor[12][3] = {
	{ 1, 1, 1 }, { 1, 0.47f, 0.27f }, { 1, 0.75f, 0.31f }, { 0.47f, 0.9f, 0.47f }, { 0.35f, 0.78f, 1 }, { 1, 0.55f, 0.78f },
	{ 0.47f, 0.63f, 1 }, { 0.67f, 0.47f, 1 }, { 1, 0.94f, 0.75f }, { 0.86f, 0.27f, 0.43f }, { 0.31f, 0.86f, 0.75f }, { 1, 0.84f, 0.35f } };

// Filho dos Deuses, who completed the divine set: the four gods go round him, each with his sign (Migal's fire, Midranda's
// star, Muspell's ice, Ramiel's feather) and his ribbon of light, under a crown of light
static void SonOfGods( const PtAura *w, float body, float more )
{
	static const float gold[3] = { 1, 0.78f, 0.34f }, pearl[3] = { 1, 0.95f, 0.82f };
	static const int sign[4] = { FX_FLAME, FX_STAR, FX_CRYSTAL, FX_FEATHER };
	const float t = A.T;
	Ground( w, 40, gold, 0 );
	Curtain( 33, body*0.62f*more, NULL, 1, 3 );
	Stand( A.Foot, 18*A.Wide, body*0.85f, FX_BEAM, gold, 0.34f );
	for ( int i=0; i<4; i++ ) {
		float at = t*0.75f + i*1.5708f, up = body*( 0.56f + 0.13f*sinf( t*1.1f + i*1.5708f ) );
		V3 c = At( at, 26, up );
		Stand( At( at, 26, -1 ), 5.5f, body*0.62f, FX_BEAM, s_God[i], 0.5f );		// a pillar of his light under each
		Face( c, 12, 12, FX_GLOW, s_God[i], 0.8f );
		if ( sign[i]==FX_FLAME ) Stand( At( at, 26, up - 8 ), 6.6f, 11, FX_FLAME, s_God[i], 1, 2.2f );
		else FaceTurned( c, 7.4f, 7.4f, sign[i]==FX_FEATHER ? 0.5f*sinf( t*1.4f ) - 0.4f : sign[i]==FX_STAR ? t*0.6f : 0, sign[i], s_God[i], 1 );
		// what he leaves behind him as he goes
		int n = A.bLight ? 3 : 9;
		for ( int k=1; k<=n; k++ ) {
			float b = at - k*0.105f, y = body*( 0.56f + 0.13f*sinf( ( t - k*0.14f )*1.1f + i*1.5708f ) );
			Face( At( b, 26, y ), 5.4f*( 1 - (float)k/( n+2 ) ), 5.4f*( 1 - (float)k/( n+2 ) ), FX_GLOW, s_God[i], 0.85f*( 1 - (float)k/( n+1 ) ) );
		}
		if ( !A.bLight || i<2 ) {
			// one ribbon each, a quarter of a turn apart
			float keep = A.T; A.T = keep + i*2.6f;
			Ribbons( 1, 23, 3, body*1.02f, 2.3f, i&1 ? -1.2f : 1.2f, s_God[i], 0.95f );
			A.T = keep;
		}
		Rise( 6, 0.24f + 0.03f*i, 24, body*1.1f, 1.8f, FX_GLOW, s_God[i], 1, 0, 0.2f );
	}
	Rise( 9, 0.13f, 24, body*1.15f, 3.6f, FX_FEATHER, pearl, 0.95f, 0, 0.25f );
	// the crown of light: a ring lying over the head, tipped a little to the viewer
	float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
	V3 side = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right, deep = Vec( -side.z*0.995f, 0.1f, side.x*0.995f );
	V3 over = Add( A.Foot, Vec( 0, A.H + ( 8 + sinf( t*1.7f )*0.7f )*A.S, 0 ) );
	Quad( over, Mul( side, 15*A.S ), Mul( deep, 15*A.S ), FX_HALO, gold, 0.95f*A.Alpha );
	Face( over, 17, 8, FX_GLOW, gold, 0.3f );
}

// Two halves of a small butterfly, opening and closing
static void Butterfly( const V3 &c, float k, float phase, const float *col, float a )
{
	float open = 0.35f + 0.65f*fabsf( sinf( A.T*9 + phase ) );
	Face( Add( c, Mul( A.Right, k*open*A.S ) ), k*open, k, FX_BUTTERFLY, col, a );
	V3 o = Add( c, Mul( A.Right, -k*open*A.S ) );
	Quad( o, Mul( A.Right, -k*open*A.S ), Mul( A.Up, k*A.S ), FX_BUTTERFLY, col, a*A.Alpha );
}

// The aura that evolves: form 1..8, steps 0..5. Each form has one theme (the wing's of the same form), and each step adds
// pieces. It stays low and light on purpose: the auras won by a feat have the pillar, the curtain and the sign overhead
static void Alma( const PtAura *w, int form, int steps, float body )
{
	static const float col[8][3] = { { 0.5f, 0.85f, 0.22f }, { 1, 0.55f, 0.86f }, { 0.55f, 0.8f, 1 }, { 0.55f, 0.32f, 0.85f },
		{ 0.35f, 0.88f, 1 }, { 0.1f, 0.66f, 0.74f }, { 1, 0.42f, 0.08f }, { 1, 0.2f, 0.1f } };
	static const float gold[3] = { 1, 0.76f, 0.3f };
	const float *c = col[form-1], t = A.T;
	const float grow = 1 + 0.07f*steps;
	Ground( w, 21 + 1.6f*form, c, 0 );
	Rise( 3 + form + 2*steps, 0.18f + 0.01f*form, 17 + form, body*( 0.5f + 0.05f*form ), 1.2f + 0.08f*form, FX_GLOW, c, 0.95f );
	const int n = N( 2 + steps + form/2 );
	for ( int i=0; i<n; i++ ) {
		float at = t*0.8f + i*6.2832f/n, h = body*( 0.42f + 0.2f*sinf( t*1.3f + i*2.1f ) ), r = 17 + form;
		V3 p = At( at, r, h );
		switch ( form ) {
		case 1: FaceTurned( p, 2.6f*grow, 3.8f*grow, t*1.3f + i*2, FX_LEAF, c, 0.95f ); break;
		case 2: Butterfly( p, 4.4f*grow, i*1.7f, c, 0.95f ); break;
		case 4: FaceTurned( p, 2.6f*grow, 6.5f*grow, sinf( t*1.5f + i )*0.6f - 0.7f, FX_PLUME, c, 0.95f ); break;
		case 5: FaceTurned( p, 2.8f*grow, 5.0f*grow, sinf( t*0.9f + i )*0.25f, FX_CRYSTAL, c, 0.95f ); break;
		case 6: Face( At( at, r, 4 ), 7*grow, 4.5f*grow, FX_MIST, c, 0.4f ); Face( p, 2.2f*grow, 2.2f*grow, FX_GLOW, c, 0.9f ); break;
		case 7: FaceTurned( p, 3.0f*grow, 5.5f*grow, sinf( t*1.5f + i )*0.5f - 0.5f, FX_FIREPLUME, c, 0.9f ); break;
		}
	}
	if ( form==3 ) Ribbons( A.bLight ? 1 : 1 + steps/2, 20, 3, body*0.7f, 1.2f, 2.0f, c, 0.85f );
	if ( form==6 ) Ribbons( A.bLight ? 1 : 2, 21, 2, body*0.3f, 1.4f + 0.1f*steps, 1.2f, c, 0.75f );
	if ( form==7 ) Flames( 6 + steps, 18, 12 + 1.4f*steps, c, 0.7f, 0.2f );
	if ( form==8 ) {
		Flames( 8 + steps, 21, 15 + 1.6f*steps, c, 0.75f, 0.2f );
		Ribbons( A.bLight ? 1 : 2, 22, 4, body*0.95f, 1.5f + 0.1f*steps, 1.6f, gold, 0.85f );
		int bolts = A.bLight ? 1 : 1 + steps/2;
		for ( int i=0; i<bolts; i++ ) {
			float ph = t*4 + i*1.9f, f = ph - floorf( ph ); int k = (int)floorf( ph );
			Stand( At( Rnd( k, i )*6.2832f, 19, 0 ), 3.6f, body*0.26f, FX_BOLT, gold, 0.85f*( 1 - f ), Rnd( k, i+9 )*50 );
		}
	}
}

// What every aura won by a feat has over the one that evolves: a pillar of its light, sparks circling wide and its own sign
// over the head, to be known from afar
static void Exclusive( const PtAura *w, float body )
{
	static const float c[7][3] = { { 1, 1, 1 }, { 1, 0.74f, 0.26f }, { 1, 1, 1 }, { 0.55f, 0.72f, 1 }, { 1, 0.45f, 0.12f }, { 1, 0.5f, 0.17f }, { 0.4f, 1, 0.75f } };
	static const float gold[3] = { 1, 0.8f, 0.4f };
	const int k = w->Kind;
	if ( k<1 || k>6 ) return;			// the GM's and the sons' of the gods have their own
	const float *col = k==2 ? s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ] : c[k];
	const float t = A.T;
	Stand( A.Foot, 17*A.Wide, body*0.82f, FX_BEAM, col, 0.26f );
	int n = N( 10 );
	for ( int i=0; i<n; i++ ) {
		float at = -t*0.9f + i*6.2832f/n;
		Face( At( at, 30, body*0.12f + sinf( t*2 + i )*2 ), 2.6f, 2.6f, FX_STAR, col, 0.9f );
	}
	V3 over = Add( A.Foot, Vec( 0, A.H + ( 10 + sinf( t*1.9f )*0.8f )*A.S, 0 ) );
	float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
	V3 side = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right, deep = Vec( -side.z*0.995f, 0.1f, side.x*0.995f );
	Face( over, 14, 9, FX_GLOW, col, 0.35f );
	switch ( k ) {
	case 1: Face( over, 8.5f, 8.5f, FX_CROWN, gold, 0.95f ); break;								// the champion's crown
	case 2: FaceTurned( over, 8, 8, t*0.5f, FX_STAR, col, 1 ); break;							// the class's star
	case 3: Quad( over, Mul( side, 12*A.S ), Mul( deep, 12*A.S ), FX_HALO, gold, 0.95f*A.Alpha ); Face( over, 4, 5, FX_CRYSTAL, col, 1 ); break;
	case 4: Stand( Add( over, Vec( 0, -6*A.S, 0 ) ), 6.5f, 15, FX_FLAME, col, 1, 4.1f ); break;		// a great flame
	case 5: Stand( Add( over, Vec( 0, -4*A.S, 0 ) ), 4.5f, 10, FX_FLAME, col, 1, 1.3f ); break;
	case 6: for ( int i=-1; i<=1; i++ ) FaceTurned( Add( over, Mul( side, i*8.0f*A.S ) ), 3.4f, i ? 4.8f : 7, -i*0.35f, FX_CRYSTAL, col, 1 ); break;
	}
}

static void Build( const PtAura *w )
{
	static const float violet[3] = { 0.66f, 0.42f, 1 }, gold[3] = { 1, 0.74f, 0.26f }, amber[3] = { 1, 0.55f, 0.1f };
	static const float blue[3] = { 0.24f, 0.44f, 1 }, sky[3] = { 0.55f, 0.72f, 1 }, brass[3] = { 1, 0.88f, 0.6f }, wood[3] = { 0.55f, 0.4f, 0.24f };
	static const float red[3] = { 1, 0.33f, 0.05f }, ember[3] = { 1, 0.45f, 0.12f }, orange[3] = { 1, 0.5f, 0.17f };
	static const float green[3] = { 0.13f, 0.85f, 0.52f }, mint[3] = { 0.4f, 1, 0.75f };
	const int lv = w->AuraLevel;						// strengthened: more light, more of everything (0..5)
	const float more = 1 + 0.16f*lv;
	const float t = A.T, body = A.H/A.S;			// body: the wearer's height (on a mount: up to the rider's head)

	if ( w->Kind>=10 && w->Kind<=17 ) { Alma( w, w->Kind-9, lv>5 ? 5 : lv, body ); return; }
	Exclusive( w, body );
	switch ( w->Kind ) {
	case 7: {										// Mestre do Jogo
		Ground( w, 36, violet, 0 );
		Curtain( 30, body*0.42f*more, violet, 0.85f, 0 );
		Ribbons( A.bLight ? 1 : 3, 24, 4, body*1.0f, 1.8f, 1.9f, violet, 0.95f );
		Stand( A.Foot, 17*A.Wide, body*0.62f, FX_BEAM, violet, 0.3f );
		int n = A.bLight ? 2 : 5;
		for ( int i=0; i<n; i++ ) {
			float ph = t*6 + i*1.7f, f = ph - floorf( ph ); int k = (int)floorf( ph );
			Stand( At( Rnd( k, i )*6.2832f, 17, 0 ), 5, body*0.36f, FX_BOLT, violet, 0.95f*( 1 - f ), Rnd( k, i+9 )*50 );
		}
		Rise( 24, 0.35f, 20, body*1.05f, 2.4f, FX_GLOW, violet, 1 );
		Face( Add( A.Foot, Vec( 0, A.H + ( 11 + sinf( t*2 )*0.8f )*A.S, 0 ) ), 8.5f, 8.5f, FX_CROWN, violet, 0.95f );
		break;
	}
	case 8: SonOfGods( w, body, more ); break;		// Filho dos Deuses
	case 1:											// Gloria Eterna
		Ground( w, 34, gold, 0 );
		Curtain( 29, body*0.34f*more, gold, 0.8f, 0 );
		Flames( 14, 20, 20, amber, 0.7f, 0 );
		Ribbons( A.bLight ? 1 : 2, 23, 6, body*0.9f, 1.5f, 1.5f, gold, 0.9f );
		Rise( 13, 0.16f, 23, body*1.1f, 4.2f, FX_FEATHER, gold, 1, 0, 0.3f );
		break;
	case 2: {										// Estrela da Classe
		const float *c = s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ];
		Ground( w, 34, c, 0 );
		Curtain( 29, body*0.3f*more, c, 0.75f, 0 );
		int n = N( 9 + lv );
		for ( int i=0; i<n; i++ ) {
			float a = t*1.1f + i*6.2832f/n;
			FaceTurned( At( a, 21, body*( 0.52f + 0.22f*sinf( t*1.6f + i*2 ) ) ), 4.6f, 4.6f, t*0.8f + i, FX_STAR, c, 0.95f );
		}
		Rise( 14, 0.25f, 21, body*0.95f, 1.6f, FX_GLOW, c, 1 );
		break;
	}
	case 3: {										// Brasao do Castelo
		Ground( w, 36, blue, -atan2f( A.Right.z, A.Right.x ) );
		Curtain( 31, body*0.32f*more, sky, 0.7f, 0 );
		for ( int i=0; i<4; i++ ) {
			V3 c = At( t*0.7f + i*1.5708f, 25, 0 );
			Stand( c, 0.32f, 12.5f, FX_LINE, wood, 0.9f );
			float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
			V3 side = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right;
			Stand( Add( Add( c, Vec( 0, 15*A.S, 0 ) ), Mul( side, 5.2f*A.S ) ), 5, 4.8f, FX_BANNER, blue, 0.95f, i*1.9f );
		}
		Rise( 12, 0.22f, 23, body*0.85f, 1.6f, FX_GLOW, sky, 1 );
		break;
	}
	case 4:											// Chama do Sobrevivente
		Ground( w, 35, red, 0 );
		Curtain( 27, body*0.36f*more, ember, 0.7f, 0 );
		Flames( 16, 23, 30*( 1 + 0.06f*lv ), red, 0.85f, 0 );
		Flames( 9, 15, 23, ember, 0.7f, 0.4f );
		Rise( 28, 0.42f, 22, body*1.0f, 1.9f, FX_GLOW, ember, 1, 0.4f );
		break;
	case 5:											// Brasa do Sobrevivente
		Ground( w, 31, orange, 0 );
		Curtain( 25, body*0.26f*more, orange, 0.75f, 0 );
		Flames( 9, 18, 13, ember, 0.6f, 0.9f );
		Rise( 22, 0.28f, 20, body*0.78f, 1.7f, FX_GLOW, orange, 0.95f, 0.3f );
		break;
	case 18: {										// Mandala dos Ciclos
		static const float sea[3] = { 0.1f, 0.85f, 0.95f }, pink[3] = { 1, 0.35f, 0.85f };
		Ground( w, 36, sea, 0 );
		Rise( 14, 0.17f, 24, body*0.75f, 1.5f, FX_GLOW, pink, 0.95f, 0, 0.3f );
		Rise( 8, 0.12f, 20, body*0.95f, 2.4f, FX_STAR, sea, 0.85f, 0, -0.25f );
		break;
	}
	case 19: {										// Anel do Eclipse
		static const float fire[3] = { 1, 0.42f, 0.03f };
		Ground( w, 35, fire, 0 );
		Rise( 20, 0.3f, 25, body*0.6f, 1.3f, FX_GLOW, fire, 1, 0.15f, 1.1f );
		Ribbons( A.bLight ? 1 : 2, 24, 2, body*0.14f, 1.3f, 2.2f, fire, 0.8f );
		break;
	}
	case 20: {										// Selo Arcano
		static const float arc[3] = { 0.36f, 0.38f, 1 };
		Ground( w, 36, arc, 0 );
		Curtain( 29, body*0.24f, arc, 0.55f, 0 );
		int n = N( 6 );
		for ( int i=0; i<n; i++ ) {
			float a = -t*0.45f + i*6.2832f/n;
			FaceTurned( At( a, 27, 9 + sinf( t*1.6f + i*2 )*3 ), 2.6f, 4.4f, sinf( t + i )*0.3f, FX_CRYSTAL, arc, 0.9f );
		}
		Rise( 12, 0.2f, 22, body*0.85f, 1.4f, FX_GLOW, arc, 1 );
		break;
	}
	case 21: {										// Selo Carmesim
		static const float blood[3] = { 1, 0.16f, 0.02f };
		Ground( w, 38, blood, 0 );
		Flames( 8, 27, 9, blood, 0.55f, 0.4f );
		Stand( A.Foot, 8*A.Wide, body*0.3f, FX_BEAM, blood, 0.3f );
		Rise( 24, 0.4f, 24, body*0.9f, 1.3f, FX_GLOW, blood, 1, 0.3f );
		break;
	}
	case 22: {										// Estrela de Prata
		static const float rose[3] = { 0.86f, 0.45f, 1 }, silver[3] = { 0.85f, 0.9f, 1 };
		Ground( w, 38, rose, -atan2f( A.Right.z, A.Right.x ) );
		for ( int i=0; i<2; i++ ) {						// two orbs of the storm going round, at the height of the shoulders
			float a = t*0.9f + i*3.1416f;
			V3 c = At( a, 25, body*0.82f + sinf( t*2 + i*3 )*2.5f );
			Face( c, 9, 9, FX_GLOW, rose, 0.6f ); Face( c, 3.6f, 3.6f, FX_GLOW, silver, 1 ); Face( c, 6, 6, FX_STAR, silver, 0.7f );
			float ph = t*5 + i*1.3f, f = ph - floorf( ph ); int k = (int)floorf( ph );
			FaceTurned( c, 4, 10, Rnd( k, i+51 )*6.2832f, FX_BOLT, silver, 0.95f*( 1-f ) );
		}
		Rise( 10, 0.16f, 22, body*0.9f, 2.2f, FX_STAR, silver, 0.9f );
		break;
	}
	case PTAURA_BOSS: {								// a boss of a whole map
		static const float own[5][3] = { { 1, 0.36f, 0.08f }, { 0.36f, 0.72f, 1 }, { 0.45f, 0.9f, 0.2f }, { 0.62f, 0.3f, 1 }, { 1, 0.68f, 0.2f } };
		const float *c = own[ w->Class>=0 && w->Class<5 ? w->Class : 0 ];
		Ground( w, 34, c, (float)w->Class*3.7f );
		int n = N( 12 );
		for ( int i=0; i<n; i++ ) {
			float a = i*6.2832f/n + t*0.12f;
			Face( At( a, 22 + 5*sinf( t*0.5f + i*2 ), 3 ), 11, 6, FX_MIST, c, 0.34f );
		}
		Rise( 26, 0.2f, 27, body*0.85f, 0.9f, FX_GLOW, c, 1, 0.25f );
		break;
	}
	case 6: {										// Fulgor das Masmorras
		Ground( w, 36, green, 0 );
		Curtain( 30, body*0.3f*more, green, 0.75f, 0 );
		int n = N( 14 );
		for ( int i=0; i<n; i++ ) {
			float a = i*6.2832f/n + t*0.18f;
			Face( At( a, 20 + 6*sinf( t*0.7f + i*2 ), 4 ), 9, 6, FX_MIST, green, 0.42f );
		}
		n = A.bLight ? 4 : 6;
		for ( int i=0; i<n; i++ )
			Face( At( t*0.55f + i*6.2832f/n, 23, body*0.4f + sinf( t*1.8f + i*1.3f )*4 ), 5.4f, 5.4f, FX_CRYSTAL, mint, 0.95f );
		Rise( 12, 0.2f, 21, body*0.75f, 1.5f, FX_GLOW, mint, 1 );
		break;
	}
	}
	if ( lv<=0 || w->Kind<=0 || w->Kind==PTAURA_BOSS ) return;
	// what the strengthening adds to any of them
	static const float *const own[9] = { gold, gold, NULL, sky, ember, orange, mint, violet, gold };
	const float *c = w->Kind==2 ? s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ] : own[w->Kind<=8 ? w->Kind : 0];
	Rise( 6*lv, 0.3f, 24, body*1.1f, 1.7f, FX_GLOW, c, 1 );
	if ( lv>=2 ) Ribbons( A.bLight ? 1 : lv/2 + 1, 27, 3, body*( 0.5f + 0.12f*lv ), 1.0f + 0.16f*lv, -1.7f, c, 0.55f + 0.09f*lv );
	if ( lv>=4 ) Stand( A.Foot, 24*A.Wide, body*0.8f, FX_BEAM, c, 0.2f );
	if ( lv>=5 ) Curtain( 37, body*0.7f, c, 0.6f, 11 );
}

// ---- a couple together ----
static const float s_BodasColor[6][3] = {		// Papel, Cristal, Prata, Ouro, Diamante
	{ 1, 1, 1 }, { 0.95f, 0.5f, 0.58f }, { 0.95f, 0.42f, 0.66f }, { 0.88f, 0.72f, 0.84f }, { 1, 0.66f, 0.3f }, { 0.8f, 0.86f, 1 } };

static void Love( const PtAura *w )
{
	const int lv = w->Couple>5 ? 5 : w->Couple;
	if ( lv<=0 || w->Love<=0.01f ) return;
	static const float rose[3] = { 0.86f, 0.16f, 0.26f }, blush[3] = { 0.96f, 0.62f, 0.66f };
	const float *c = s_BodasColor[lv], body = A.H/A.S, t = A.T, keep = A.Alpha;
	A.Alpha *= w->Love;
	// petals coming down round the body, tumbling
	int n = N( 7 + 2*lv );
	for ( int i=0; i<n; i++ ) {
		float p = t*0.13f*( 0.7f + 0.6f*Rnd( i, 21 ) ) + Rnd( i, 22 ); p -= floorf( p );
		float ang = Rnd( i, 23 )*6.2832f + t*0.35f + p*2.4f, r = 15 + 9*Rnd( i, 24 ) + 2.5f*sinf( t*1.1f + i );
		V3 at = At( ang, r, body*1.12f*( 1-p ) + 1 );
		float turn = t*( 0.7f + Rnd( i, 25 ) ) + i, tip = cosf( t*1.7f*( 0.6f + Rnd( i, 26 ) ) + i*2 ), size = ( 1.7f + 0.8f*Rnd( i, 27 ) )*A.S;
		float s = sinf( turn ), k = cosf( turn ), wide = 0.3f + 0.7f*fabsf( tip );
		V3 x = Add( Mul( A.Right, k ), Mul( A.Up, s ) ), y = Add( Mul( A.Right, -s ), Mul( A.Up, k ) );
		float show = sinf( p*3.1416f ); show = show>0.35f ? 1 : show/0.35f;
		Quad( at, Mul( x, size*wide ), Mul( y, size*1.15f ), FX_PETAL, i%3==0 ? blush : i%3==1 || lv<3 ? rose : c, 0.95f*show*A.Alpha, Rnd( i, 28 )*20 );
	}
	// a few hearts, one after the other, going up from the shoulders
	n = A.bLight ? 1 : 2 + lv/2;
	for ( int i=0; i<n; i++ ) {
		float ph = t*0.24f + (float)i/n, p = ph - floorf( ph ); int k = (int)floorf( ph );
		float ang = Rnd( k, i+31 )*6.2832f, size = 2.2f + 1.0f*Rnd( k, i+32 );
		V3 at = At( ang + 0.25f*sinf( t*1.4f + i ), 11, body*( 0.72f + 0.5f*p ) );
		float beat = 1 + 0.1f*sinf( t*5 + i*2 );
		Face( at, size*beat, size*beat, FX_HEART, lv>=3 ? c : s_BodasColor[1], 0.85f*sinf( p*3.1416f ), (float)i );
	}
	Rise( 3 + 3*lv, 0.2f, 21, body*0.95f, 1.4f, FX_GLOW, c, 0.8f );
	if ( lv>=4 ) Ribbons( 1, 21, 5, body*0.85f, 1.1f, 1.1f, c, 0.5f );
	// the thread, drawn once for the two
	const int segs = A.bLight ? 8 : 18;
	V3 to = V3{ w->Mate[0], w->Mate[1], w->Mate[2] };
	float len = sqrtf( to.x*to.x + to.y*to.y + to.z*to.z );
	if ( w->bThread && len>10 && s_nVerts+6*segs<=AU_VERTS ) {
		float a = A.Alpha*( 0.5f + 0.08f*lv )*( len>PTLOVE_THREAD-60 ? ( PTLOVE_THREAD-len )/60 : 1 ), sag = len*0.09f;
		V3 start = Add( A.Foot, Vec( 0, A.H*0.58f, 0 ) ), p[20], off[20];
		for ( int i=0; i<=segs; i++ ) {
			float y = (float)i/segs;
			p[i] = Add( start, Add( Mul( to, y ), Vec( 0, -sag*4*y*( 1-y ) + sinf( t*1.3f + y*5 )*1.2f*4*y*( 1-y ), 0 ) ) );
		}
		for ( int i=0; i<=segs; i++ ) {
			V3 d = Add( p[ i<segs ? i+1 : i ], Mul( p[ i<segs ? i : i-1 ], -1 ) );
			float dr = d.x*A.Right.x + d.y*A.Right.y + d.z*A.Right.z, du = d.x*A.Up.x + d.y*A.Up.y + d.z*A.Up.z, l = sqrtf( dr*dr + du*du );
			off[i] = l>1e-3f ? Mul( Add( Mul( A.Right, -du/l ), Mul( A.Up, dr/l ) ), 3.4f*A.S ) : Mul( A.Up, 3.4f*A.S );
		}
		for ( int i=0; i<segs && a>0.004f; i++ ) {
			static const int k[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
			for ( int j=0; j<6; j++ ) {
				int s = i + k[j][1]; float x = k[j][0]*2.0f - 1;
				Vertex( Add( p[s], Mul( off[s], x ) ), x, (float)s/segs, FX_THREAD, len, c, a );
			}
		}
	}
	A.Alpha = keep;
}

// ---- wings ----
// Each wing is an arched arm from the back to the hand and rows of pieces (feathers, leaves, splinters...) set
// along it like a fan, the long ones first and shorter ones over their roots. It lies in a sheet hinged at the
// back, and beats by turning the sheet; the pieces bend out of the sheet towards their tips. Three pairs are made otherwise: skin on fingers
// (WebWing) and the butterfly's (ButterflyWing).
struct WingLook {
	int			Kind;					// of the pieces
	float		Main[3], Cover[3];		// colours: the long pieces, the shortest ones
	float		Accent[3];				// what the colours turn to as the wings are strengthened
	float		Tip;					// how light the tips are (below 1)
	int			n, Rows;				// pieces in a row
	float		Long, Short;			// longest (near the hand) and shortest (by the body)
	float		Width;					// of a piece, half
	float		ArmX, ArmY;				// the hand: out and up
	float		First, Last;			// the fan: degrees over the horizon of the outer and the inner piece
	float		Bend, Curl;				// of a piece: out of the sheet, and in it
	float		Beat, Speed;			// degrees, turns a second
	int			Spark;					// what falls from them
	float		Shine;					// the light round them before any strengthening
};
static const WingLook s_Wing[PTWING_KINDS] = {
	// 1 Asas de Folha
	{ FX_LEAF,	{ 0.3f, 0.52f, 0.17f }, { 0.56f, 0.66f, 0.24f }, { 1, 0.8f, 0.25f }, 0.45f, 11, 4, 31, 13, 4.0f, 15, 13, 62, -74, 0.2f, -0.08f, 9, 0.36f, FX_LEAF, 0.1f },
	// 2 Asas de Andorinha
	{ FX_PLUME,	{ 0.13f, 0.21f, 0.46f }, { 0.3f, 0.5f, 0.8f }, { 0.2f, 0.9f, 1 }, 0.45f, 15, 4, 44, 11, 2.7f, 16, 14, 40, -82, 0.24f, -0.16f, 13, 0.5f, FX_FEATHER, 0.08f },
	// 3 Asas de Cristal
	{ FX_SHARD,	{ 0.26f, 0.62f, 0.86f }, { 0.62f, 0.85f, 0.95f }, { 0.95f, 0.6f, 1 }, 0.4f, 11, 3, 42, 13, 3.1f, 14, 13, 70, -66, 0.08f, 0, 6, 0.28f, FX_GLOW, 0.2f },
	// 4 Asas da Estrela (in the class's colour)
	{ FX_PLUME,	{ 1, 1, 1 }, { 1, 0.97f, 0.9f }, { 1, 0.92f, 0.55f }, 0.4f, 15, 4, 42, 14, 2.9f, 16, 15, 64, -76, 0.24f, -0.1f, 10, 0.4f, FX_STAR, 0.16f },
	// 5 Asas do Castelo
	{ FX_PLUME,	{ 0.88f, 0.87f, 0.84f }, { 0.3f, 0.42f, 0.74f }, { 1, 0.84f, 0.42f }, 0.7f, 16, 4, 45, 15, 3.0f, 18, 15, 56, -78, 0.26f, -0.1f, 9, 0.34f, FX_FEATHER, 0.1f },
	// 6 Asas de Brasa
	{ FX_FIREPLUME, { 1, 0.24f, 0.05f }, { 1, 0.5f, 0.12f }, { 1, 0.2f, 0.5f }, 0, 13, 3, 45, 17, 5.2f, 16, 15, 66, -70, 0.26f, -0.12f, 11, 0.46f, FX_GLOW, 0.24f },
	// 7 Asas da Masmorra (skin on fingers)
	{ FX_WEB,	{ 0.08f, 0.46f, 0.32f }, { 0.36f, 0.62f, 0.5f }, { 0.55f, 1, 0.3f }, 0, 5, 1, 45, 25, 1, 13, 17, 44, -76, 0.12f, -0.2f, 15, 0.42f, FX_GLOW, 0.1f },
	// 8 Asas da Gloria
	{ FX_PLUME,	{ 1, 0.6f, 0.09f }, { 1, 0.88f, 0.48f }, { 1, 0.96f, 0.82f }, 0.45f, 17, 4, 49, 16, 3.1f, 19, 17, 66, -76, 0.26f, -0.1f, 10, 0.34f, FX_FEATHER, 0.22f },
	// 9 Asas do Mestre
	{ FX_SHARD,	{ 0.46f, 0.14f, 1 }, { 0.8f, 0.55f, 1 }, { 1, 0.35f, 0.85f }, 0.2f, 14, 3, 50, 16, 3.1f, 18, 17, 74, -70, 0.1f, 0, 8, 0.32f, FX_GLOW, 0.28f },
	// 10 Asas do Corvo
	{ FX_PLUME,	{ 0.1f, 0.08f, 0.16f }, { 0.2f, 0.16f, 0.32f }, { 0.55f, 0.1f, 0.85f }, 0.16f, 16, 4, 47, 15, 3.1f, 17, 15, 48, -82, 0.3f, -0.18f, 12, 0.38f, FX_MIST, 0.14f },
	// 11 Asas de Fada
	{ FX_BUTTERFLY, { 0.9f, 0.45f, 0.68f }, { 0.5f, 0.52f, 0.85f }, { 0.5f, 1, 0.95f }, 0, 2, 1, 47, 36, 1, 0, 0, 0, 0, 0.16f, 0, 24, 0.62f, FX_GLOW, 0.14f },
	// 12 Asas de Dragao (skin on fingers)
	{ FX_WEB,	{ 0.56f, 0.1f, 0.07f }, { 0.5f, 0.41f, 0.33f }, { 1, 0.55f, 0.1f }, 0, 6, 1, 55, 29, 1.5f, 15, 21, 52, -80, 0.16f, -0.22f, 16, 0.32f, FX_GLOW, 0.12f },
	// 13 Asas da Mare
	{ FX_WATER,	{ 0.06f, 0.5f, 0.72f }, { 0.4f, 0.88f, 0.95f }, { 0.5f, 0.6f, 1 }, 0, 13, 3, 45, 16, 4.6f, 16, 15, 60, -74, 0.28f, -0.2f, 9, 0.3f, FX_GLOW, 0.2f },
	// 14 Asas de Fenix (the feathers first, fire over their roots; and a tail)
	{ FX_PLUME,	{ 0.86f, 0.1f, 0.04f }, { 1, 0.62f, 0.12f }, { 1, 0.7f, 0.2f }, 0.08f, 16, 3, 50, 16, 3.3f, 18, 17, 70, -76, 0.28f, -0.14f, 11, 0.36f, FX_FEATHER, 0.3f },
	// ---- the collection (15 on): bought with gems or found, and his for good ----
	// 15 Asas do Alvorecer: white, many thin pointed feathers
	{ FX_PLUME,	{ 0.8f, 0.83f, 0.86f }, { 0.97f, 0.97f, 0.99f }, { 0.75f, 0.95f, 1 }, 0.85f, 19, 4, 49, 11, 2.3f, 17, 17, 50, -84, 0.22f, -0.14f, 11, 0.42f, FX_FEATHER, 0.14f },
	// 16 Asas do Guardiao: silver and lilac under a bronze arm
	{ FX_PLUME,	{ 0.46f, 0.42f, 0.66f }, { 0.82f, 0.8f, 0.86f }, { 0.7f, 0.55f, 1 }, 0.62f, 15, 4, 46, 14, 3.3f, 17, 20, 58, -80, 0.2f, -0.12f, 10, 0.38f, FX_FEATHER, 0.1f },
	// 17 Asas do Serafim: six white wings bound in gold
	{ FX_PLUME,	{ 0.9f, 0.9f, 0.88f }, { 1, 0.98f, 0.9f }, { 1, 0.86f, 0.4f }, 0.8f, 9, 3, 47, 24, 3.3f, 15, 9, 27, -13, 0.12f, -0.2f, 11, 0.44f, FX_STAR, 0.2f },
	// 18 Asas de Geada: great fans of white and lilac ice
	{ FX_SHARD,	{ 0.62f, 0.62f, 0.88f }, { 0.9f, 0.9f, 1 }, { 0.6f, 0.9f, 1 }, 0.9f, 10, 3, 44, 18, 5.6f, 16, 15, 56, -64, 0.14f, -0.04f, 8, 0.3f, FX_GLOW, 0.24f },
	// 19 Asas da Tempestade: blades of blue light on a steel frame
	{ FX_BLADE,	{ 0.07f, 0.6f, 0.95f }, { 0.55f, 0.88f, 1 }, { 0.6f, 0.5f, 1 }, 0.75f, 8, 2, 45, 17, 3.7f, 17, 17, 46, -66, 0.14f, -0.1f, 12, 0.46f, FX_GLOW, 0.22f },
	// 20 Asas do Relojoeiro: golden blades apart, small white feathers, rods and blue stones
	{ FX_BLADE,	{ 0.96f, 0.68f, 0.1f }, { 1, 0.86f, 0.36f }, { 1, 0.95f, 0.7f }, 0.55f, 6, 1, 45, 24, 4.6f, 17, 15, 62, -56, 0.12f, -0.16f, 9, 0.32f, FX_GLOW, 0.08f },
	// 21 Asas da Serpe: two pairs of red bone with pale skin
	{ FX_WEB,	{ 0.6f, 0.52f, 0.5f }, { 0.7f, 0.1f, 0.04f }, { 1, 0.6f, 0.2f }, 0, 6, 1, 47, 24, 1.25f, 14, 18, 46, -62, 0.14f, -0.2f, 14, 0.4f, FX_GLOW, 0.08f },
	// 22 Asas da Reliquia: golden arms raised, the long feathers hanging from them
	{ FX_PLUME,	{ 0.93f, 0.52f, 0.14f }, { 1, 0.82f, 0.55f }, { 1, 0.95f, 0.75f }, 0.8f, 13, 4, 54, 17, 3.2f, 13, 27, -48, -100, 0.1f, 0.1f, 6, 0.26f, FX_GLOW, 0.14f } };

static V3 V( const float *f ) { return Vec( f[0], f[1], f[2] ); }

// How the wing being built lies: Out along it, Up, and Off out of its sheet, away from the body
static struct {
	V3		Root, Out, Up, Off;
	float	S, Lift, Flex, Alpha;		// S: size; Flex: the tips lag behind the beat
	int		Segs;
	BOOL	bCast;						// only for the shadow: narrow pointed pieces, nothing that is light
	V3 On( float x, float y, float off = 0 ) const { return Add( Root, Add( Add( Mul( Out, x*S ), Mul( Up, y*S ) ), Mul( Off, off*S ) ) ); }
} W;

// The place v (0 root .. 1 tip) of a piece starting at (x, y), leaning a over the horizon
static V3 Along( float x, float y, float a, float len, float bend, float curl, float v )
{
	float c = cosf( a ), s = sinf( a ), l = len*v, k = curl*len*v*v;
	return W.On( x + c*l - s*k, y + s*l + c*k, ( bend + W.Flex )*len*v*v );
}

static void Piece( float x, float y, float a, float len, float half, float bend, float curl, int kind, const float *col, float al, float seed )
{
	al *= W.Alpha;
	if ( al<=0.004f || s_nVerts+6*W.Segs>AU_VERTS ) return;
	V3 ac = Mul( Add( Mul( W.Up, cosf( a ) ), Mul( W.Out, -sinf( a ) ) ), half*W.S ), p0 = W.On( x, y );
	for ( int i=0; i<W.Segs; i++ ) {
		float v0 = (float)i/W.Segs, v1 = (float)( i+1 )/W.Segs;
		V3 p1 = Along( x, y, a, len, bend, curl, v1 ), no = Mul( ac, -1 );
		if ( W.bCast ) {								// to a point at the tip
			V3 a0 = Mul( ac, 0.8f*( 1-v0*v0 ) ), a1 = Mul( ac, 0.8f*( 1-v1*v1 ) );
			Vertex( Add( p0, Mul( a0, -1 ) ), 0, 0, kind, 0, col, 1 ); Vertex( Add( p0, a0 ), 0, 0, kind, 0, col, 1 ); Vertex( Add( p1, a1 ), 0, 0, kind, 0, col, 1 );
			Vertex( Add( p0, Mul( a0, -1 ) ), 0, 0, kind, 0, col, 1 ); Vertex( Add( p1, a1 ), 0, 0, kind, 0, col, 1 ); Vertex( Add( p1, Mul( a1, -1 ) ), 0, 0, kind, 0, col, 1 );
			p0 = p1;
			continue;
		}
		Vertex( Add( p0, no ), -1, v0*2-1, kind, seed, col, al ); Vertex( Add( p0, ac ), 1, v0*2-1, kind, seed, col, al ); Vertex( Add( p1, ac ), 1, v1*2-1, kind, seed, col, al );
		Vertex( Add( p0, no ), -1, v0*2-1, kind, seed, col, al ); Vertex( Add( p1, ac ), 1, v1*2-1, kind, seed, col, al ); Vertex( Add( p1, no ), -1, v1*2-1, kind, seed, col, al );
		p0 = p1;
	}
}

static void Mix( float *out, const float *a, const float *b, float k, float light = 1 )
{
	for ( int i=0; i<3; i++ ) { out[i] = ( a[i] + ( b[i]-a[i] )*k )*light; if ( out[i]>1 ) out[i] = 1; }
}

static void FeatherWing( const WingLook &k, const float *main, const float *cover, float light )
{
	int n = A.bLight ? ( k.n*3 + 4 )/5 : k.n, rows = A.bLight && k.Rows>2 ? 2 : k.Rows;
	float wide = k.Width*( A.bLight ? 1.5f : 1 );
	static const float cut[4] = { 1, 0.6f, 0.37f, 0.2f };
	for ( int row=0; row<rows; row++ ) {
		float base[3]; Mix( base, main, cover, rows>1 ? (float)row/( rows-1 ) : 0 );
		for ( int i=n-1; i>=0; i-- ) {
			float f = n>1 ? (float)i/( n-1 ) : 0, g = 1-f;				// 0 at the hand, 1 by the body
			float x = k.ArmX*( g*g + f*g ), y = k.ArmY*( g*g + 2.3f*f*g );
			float a = ( k.First + ( k.Last-k.First )*powf( f, 0.82f ) )*0.01745f + W.Lift + sinf( A.T*1.7f + i*0.6f + row )*0.022f + row*0.05f;
			float len = k.Short + ( k.Long-k.Short )*( f<0.1f ? 0.88f + f*1.2f : powf( ( 1-f )/0.9f, 0.85f ) );
			float col[3]; Mix( col, base, base, 0, light*( 0.93f + 0.14f*Rnd( i, row+3 ) ) );
			Piece( x, y, a, len*cut[row], wide*( row ? 1.08f - row*0.07f : 1 ), k.Bend, k.Curl, k.Kind, col, 1, k.Tip + (float)( i + ( row==rows-1 && rows>1 ? 100 : row*20 ) ) );
		}
	}
}

static void WebWing( const WingLook &k, const float *main, const float *bone, float light )
{
	const int n = k.n, across = A.bLight ? 2 : 4, down = A.bLight ? 3 : 6;
	float wx = k.ArmX*0.8f, wy = k.ArmY, ang[8], len[8], col[3], bc[3];
	Mix( col, main, main, 0, light ); Mix( bc, bone, bone, 0, light );
	for ( int i=0; i<n; i++ ) {
		float f = (float)i/( n-1 );
		ang[i] = ( k.First + ( k.Last-k.First )*f )*0.01745f + W.Lift + sinf( A.T*1.4f + i*0.7f )*0.02f;
		len[i] = k.Long + ( k.Short-k.Long )*powf( f, 0.8f );
	}
	// the skin: between two fingers, and from the last one to the back
	float al = W.Alpha;
	for ( int i=0; i<n; i++ )
		for ( int j=0; j<across; j++ )
			for ( int d=0; d<down; d++ ) {
				if ( s_nVerts+6>AU_VERTS ) return;
				static const int c[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
				for ( int v=0; v<6; v++ ) {
					float q = (float)( j + c[v][0] )/across, r = (float)( d + c[v][1] )/down;
					V3 p = Along( wx, wy, ang[i], len[i], k.Bend, k.Curl, r ), o;
					if ( i+1<n ) o = Along( wx, wy, ang[i+1], len[i+1], k.Bend, k.Curl, r );
					else o = W.On( wx*( 1-r ) + 1.0f*r, wy*( 1-r ) - 13*r );
					p = Add( Mul( p, 1-q ), Mul( o, q ) );
					p = Add( p, Mul( W.Off, ( 1.6f + 1.2f*sinf( A.T*2.1f + i + r*3 ) )*4*q*( 1-q )*r*W.S ) );		// the wind in it
					Vertex( p, q*2-1, r, FX_WEB, (float)i, col, al );
				}
			}
	for ( int i=n-1; i>=0; i-- ) {
		Piece( wx, wy, ang[i], len[i], k.Width*0.9f, k.Bend, k.Curl, FX_BONE, bc, 1, 0 );
	}
	float ex = wx*0.95f, ey = wy*0.1f, up = atan2f( wy-ey, wx-ex );						// the arm: back, elbow, wrist, and a claw
	Piece( 0, 0, atan2f( ey, ex ), sqrtf( ex*ex + ey*ey )*1.25f, k.Width*1.7f, 0, 0, FX_BONE, bc, 1, 0 );
	Piece( ex, ey, up, sqrtf( ( wx-ex )*( wx-ex ) + ( wy-ey )*( wy-ey ) )*1.2f, k.Width*1.6f, 0, 0, FX_BONE, bc, 1, 0 );
	Piece( wx, wy, 1.9f + W.Lift, 7.5f*k.Width, k.Width*1.2f, 0, -0.35f, FX_BONE, bc, 1, 0 );
}

static void ButterflyWing( const WingLook &k, const float *main, const float *cover, float light )
{
	const int nx = A.bLight ? 3 : 6;
	for ( int low=1; low>=0; low-- ) {
		float size = low ? k.Short : k.Long, a = W.Lift*0.7f + ( low ? -0.1f : 0.04f )*sinf( A.T*k.Speed*6.2832f - 0.7f ), col[3];
		Mix( col, low ? cover : main, main, 0, light );
		float c = cosf( a ), s = sinf( a );
		if ( s_nVerts+6*nx>AU_VERTS ) return;
		for ( int i=0; i<nx; i++ ) {
			static const int q[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
			for ( int v=0; v<6; v++ ) {
				float u = (float)( i + q[v][0] )/nx, y = q[v][1]*2.0f-1, px = u*size, py = y*size;
				if ( W.bCast ) py = ( low ? -0.35f : 0.3f )*size + py*0.55f*sinf( 0.3f + u*2.6f );		// the shape itself is drawn in the shader
				V3 p = W.On( px*c - py*s, px*s + py*c + ( low ? 1.0f : 0 ), ( k.Bend + W.Flex )*size*u*u );
				Vertex( p, u*2-1, y, low ? FX_BUTTERFLY2 : FX_BUTTERFLY, 0, col, W.Alpha );
			}
		}
	}
}

// A rod of metal or horn from (x,y) to (x2,y2), in the wing's own plane
static void Rod( float x, float y, float x2, float y2, float half, const float *col, float curl = 0 )
{
	float dx = x2-x, dy = y2-y;
	Piece( x, y, atan2f( dy, dx ), sqrtf( dx*dx + dy*dy ), half, 0, curl, FX_BONE, col, 1, 0 );
}
// A stone set in the wing, with its own light
static void Stone( float x, float y, float size, const float *col, float off = 1.2f )
{
	V3 c = W.On( x, y, off );
	Face( c, size*2.4f, size*2.4f, FX_GLOW, col, 0.55f );
	Face( c, size, size*1.25f, FX_CRYSTAL, col, 1 );
}

// What the wings of the collection have over their fan. front: false before the fan is drawn (it lies behind), true after
static void Dress( const PtAura *w, const WingLook &k, const float *main, const float *cover, float light )
{
	static const float gold[3] = { 1, 0.74f, 0.22f }, bronze[3] = { 0.62f, 0.44f, 0.2f }, steel[3] = { 0.34f, 0.38f, 0.52f },
		blue[3] = { 0.2f, 0.6f, 1 }, white[3] = { 0.95f, 0.96f, 1 }, flame[3] = { 1, 0.45f, 0.08f }, ice[3] = { 0.75f, 0.8f, 1 }, horn[3] = { 1, 0.7f, 0.3f };
	const float ax = k.ArmX, ay = k.ArmY;
	switch ( w->Wing ) {
	case 15: {								// a second, short fan of points standing over the shoulder
		WingLook top = k;
		top.Rows = 2; top.n = 8; top.Long = 25; top.Short = 9; top.Width = 2.0f; top.First = 104; top.Last = 46; top.ArmX = 8; top.ArmY = 15;
		FeatherWing( top, white, white, light );
		break;
	}
	case 16:
		Rod( 0, 1, ax*0.45f, ay*0.75f, 3.4f, bronze );
		Rod( ax*0.4f, ay*0.7f, ax*1.04f, ay*1.05f, 3.0f, bronze );
		Rod( ax*0.45f, ay*0.75f, ax*0.3f, ay*1.45f, 1.7f, gold, 0.35f );		// spurs
		Rod( ax*0.95f, ay*1.02f, ax*1.2f, ay*1.5f, 1.8f, gold, 0.3f );
		Rod( 1, -1, ax*0.8f, ay*0.45f, 1.5f, gold, -0.15f );
		Stone( ax*0.45f, ay*0.75f, 2.0f, ice );
		break;
	case 17:
		Rod( 0, 0, ax*0.55f, ay*0.95f, 1.9f, gold, 0.1f );
		Rod( ax*0.55f, ay*0.95f, ax*1.15f, ay*1.05f, 1.6f, gold, -0.2f );
		Rod( ax*0.55f, ay*0.95f, ax*0.45f, ay*1.75f, 1.0f, gold, 0.45f );
		break;
	case 19:
		Rod( 0, 0, ax*0.5f, ay*0.9f, 2.7f, steel );
		Rod( ax*0.5f, ay*0.9f, ax*1.1f, ay*1.05f, 2.3f, steel );
		Rod( ax*0.5f, ay*0.9f, ax*0.4f, ay*1.55f, 1.5f, steel, 0.3f );
		Rod( ax*1.0f, ay*1.0f, ax*1.3f, ay*1.6f, 1.6f, steel, 0.35f );
		Stone( ax*0.5f, ay*0.9f, 2.2f, blue );
		if ( !W.bCast ) for ( int i=0; i<( A.bLight ? 2 : 5 ); i++ ) {		// lightning leaping among the blades
			float ph = A.T*3.2f + i*1.37f, f = ph - floorf( ph ); int n = (int)floorf( ph );
			float a = ( k.First + ( k.Last-k.First )*Rnd( n, i+41 ) )*0.01745f + W.Lift, d = 14 + 24*Rnd( n, i+42 );
			V3 c = W.On( ax + cosf( a )*d, ay + sinf( a )*d, 2 );
			FaceTurned( c, 4.2f*W.S/A.S, 11*W.S/A.S, a - 1.5708f, FX_BOLT, white, 0.95f*( 1-f ) );
		}
		break;
	case 20: {
		WingLook little = k;
		little.Kind = FX_PLUME; little.Rows = 2; little.n = 9; little.Long = 21; little.Short = 10; little.Width = 2.6f; little.First = 30; little.Last = -88; little.ArmX = 9; little.ArmY = 8; little.Tip = 0.85f;
		FeatherWing( little, white, white, light );
		Rod( 1, 0, ax*0.55f, ay*0.7f, 2.3f, gold );
		Rod( ax*0.55f, ay*0.7f, ax, ay, 2.0f, gold );
		Rod( ax*0.4f, ay*0.5f, ax*0.2f, ay*2.0f, 1.3f, gold );		// the two rods standing up
		Rod( ax*0.65f, ay*0.8f, ax*0.62f, ay*2.3f, 1.3f, gold );
		Rod( ax*0.55f, ay*0.7f, ax*0.75f, -4, 1.6f, gold );
		Stone( ax*0.55f, ay*0.7f, 2.4f, blue ); Stone( ax, ay, 2.0f, blue ); Stone( ax*0.75f, -4, 1.6f, blue ); Stone( ax*0.4f, ay*0.5f, 1.4f, blue );
		break;
	}
	case 21:								// golden horns at the wrist and along the arm
		Rod( ax*0.8f, ay, ax*1.25f, ay*1.45f, 1.9f, horn, 0.4f );
		Rod( ax*0.8f, ay, ax*0.5f, ay*1.4f, 1.4f, horn, -0.4f );
		Rod( ax*0.5f, ay*0.55f, ax*0.2f, ay*1.0f, 1.3f, horn, -0.35f );
		Rod( ax*0.3f, ay*0.3f, 0, ay*0.65f, 1.1f, horn, -0.3f );
		Stone( ax*0.45f, ay*0.5f, 1.5f, flame );
		break;
	case 22:
		Rod( 1, 2, ax*0.75f, ay*0.55f, 3.0f, gold );
		Rod( ax*0.75f, ay*0.55f, ax, ay, 3.6f, gold );
		Rod( ax, ay, ax*0.55f, ay*1.38f, 2.6f, gold, -0.45f );		// the head of the arm, curled inwards
		Rod( ax, ay, ax*1.6f, ay*1.3f, 1.6f, gold, 0.3f );
		Rod( ax*0.75f, ay*0.55f, ax*1.45f, ay*0.7f, 1.3f, gold, 0.35f );
		Rod( 1, 2, ax*0.5f, -ay*0.45f, 2.0f, gold, -0.2f );
		Stone( ax, ay, 2.0f, flame ); Stone( ax*0.75f, ay*0.55f, 1.6f, flame );
		break;
	}
}

static void OneWing( const PtAura *w, const WingLook &k, float side, const float *main, const float *cover, float size, float tilt, float alpha )
{
	const float deg = 0.01745f, ph = ( w->Flap + w->Phase )*k.Speed*6.2832f;
	float beat = ( sinf( ph ) + 0.18f*sinf( ph*2 + 0.6f ) )*k.Beat*( 1 - 0.35f*w->Fold );
	float turn = ( 26 + 34*w->Fold + beat )*deg;			// how far the sheet is turned out of the back
	W.S = size*A.S;
	W.Up = V( w->Spine );
	W.Out = Add( Mul( V( w->Side ), side*cosf( turn ) ), Mul( V( w->Behind ), sinf( turn ) ) );
	W.Off = Add( Mul( V( w->Side ), -side*sinf( turn ) ), Mul( V( w->Behind ), cosf( turn ) ) );
	W.Root = Add( Add( A.Foot, V( w->Back ) ), Add( Mul( V( w->Behind ), 2.0f*A.S ), Mul( V( w->Side ), side*1.4f*A.S ) ) );
	W.Lift = -beat*0.4f*deg + tilt*deg - 0.24f*w->Fold;
	W.Flex = -0.07f*cosf( ph )*k.Beat/10*( 1 - 0.5f*w->Fold );
	W.Alpha = A.Alpha*alpha;
	W.Segs = A.bLight ? 2 : 4;
	float light = 0.94f + 0.16f*( W.Off.x*0.35f + W.Off.y*0.5f - W.Off.z*0.5f );		// lit from above and one side, so the two wings differ a little
	// the pairs behind the great one carry no ornaments (size, tilt: only the first pair has tilt 0 and full light)
	const BOOL dress = w->Wing>=15 && tilt==0 && alpha>=1 && !W.bCast;
	if ( k.Kind==FX_WEB ) WebWing( k, main, cover, light );
	else if ( k.Kind==FX_BUTTERFLY ) ButterflyWing( k, main, cover, light );
	else FeatherWing( k, main, cover, light );
	if ( dress ) Dress( w, k, main, cover, light );
	if ( w->Wing==14 ) {									// Fenix: fire along the arm
		WingLook fire = k;
		static const float hot[3] = { 1, 0.42f, 0.07f };
		fire.Kind = FX_FIREPLUME; fire.Rows = 1; fire.n = 11; fire.Long = 27; fire.Short = 13; fire.Width = 4.6f; fire.Tip = 0;
		W.Alpha *= 0.85f;
		FeatherWing( fire, hot, hot, 1 );
	}
}

// Fenix: long feathers with eyes, trailing from under the wings
static void Tail( const PtAura *w, const float *col )
{
	int n = A.bLight ? 3 : 5;
	V3 down = Mul( V( w->Spine ), -1 ), back = V( w->Behind ), right = V( w->Side );
	W.S = A.S; W.Alpha = A.Alpha; W.Segs = A.bLight ? 3 : 6; W.Flex = 0; W.Off = back;
	W.Root = Add( Add( A.Foot, V( w->Back ) ), Add( Mul( back, 3*A.S ), Mul( down, 11*A.S ) ) );
	for ( int i=0; i<n; i++ ) {
		float s = ( i - ( n-1 )*0.5f )/( n*0.5f ), sway = sinf( A.T*1.5f + i*0.9f )*0.1f;
		float lean = 0.42f + 0.5f*w->Fold;
		W.Out = right; W.Up = Add( Mul( down, -cosf( lean ) ), Mul( back, -sinf( lean ) ) );		// Up points up the back: the feathers go the other way
		Piece( s*1.6f, 0, -1.5708f + s*0.55f + sway, 36 - 8*fabsf( s ), 2.7f, 0.22f + 0.1f*sinf( A.T*1.9f + i ), s*0.2f, FX_EYEPLUME, col, 1, 0.4f + (float)i );
	}
}

static void Wings( const PtAura *w, const float *camZ )
{
	if ( w->Wing<1 || w->Wing>PTWING_KINDS ) return;
	const WingLook &k = s_Wing[w->Wing-1];
	const int lv = w->WingLevel<0 ? 0 : w->WingLevel>PTWING_LEVELS ? PTWING_LEVELS : w->WingLevel;
	static const float glow[PTWING_LEVELS+1] = { 0, 0.3f, 0.5f, 0.7f, 0.85f, 1 };
	float main[3], cover[3], shine[3];
	const float *own = w->Wing==4 ? s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ] : k.Main;
	Mix( main, own, k.Accent, 0.07f*lv ); Mix( cover, k.Cover, k.Accent, 0.13f*lv );
	Mix( shine, w->Wing==10 ? k.Accent : own, k.Accent, 0.12f*lv );
	const float grown = w->Feathers<=0 ? 0 : w->Feathers>=PTWING_FEATHERS ? 1 : (float)w->Feathers/PTWING_FEATHERS;		// every feather shows a little
	float size = 0.88f + 0.03f*lv + 0.12f*grown;
	V3 back = Add( A.Foot, V( w->Back ) );
	s_Glow = glow[lv];
	memcpy( s_Light, w->Light, sizeof(s_Light) );

	// the light round them
	float a = k.Shine + 0.07f*lv + 0.16f*grown;
	Face( Add( back, Mul( V( w->Behind ), 3*A.S ) ), 46*size, 40*size, FX_MIST, shine, a*( 0.9f + 0.1f*sinf( A.T*2 ) ) );
	if ( lv>=4 ) {											// a ring of letters behind the shoulders
		float r = ( 16 + ( lv-4 )*4 )*A.S;
		Quad( Add( back, Add( Mul( V( w->Behind ), 2.5f*A.S ), Mul( V( w->Spine ), 7*A.S ) ) ), Mul( V( w->Side ), r ), Mul( V( w->Spine ), r ), FX_HALO, shine, 0.9f*A.Alpha );
	}
	if ( w->Wing==14 ) Tail( w, main );
	// the one farther from the viewer first
	float z = ( w->Side[0]*camZ[0] + w->Side[1]*camZ[1] + w->Side[2]*camZ[2] );
	float first = z>0 ? 1.0f : -1.0f;
	for ( int i=0; i<2; i++ ) {
		float side = i ? -first : first;
		if ( lv>=5 && !A.bLight ) OneWing( w, k, side, shine, shine, size*1.2f, 5, 0.2f );			// a larger shade of the wings behind them
		if ( w->Wing==8 || w->Wing==9 ) OneWing( w, k, side, main, cover, size*0.62f, -46, 1 );		// these have a second, lower pair
		if ( w->Wing==17 ) { OneWing( w, k, side, main, cover, size*0.86f, -50, 1 ); OneWing( w, k, side, main, cover, size*0.92f, 48, 1 ); }		// the seraph's six
		if ( w->Wing==18 ) { if ( !A.bLight ) OneWing( w, k, side, cover, cover, size*1.1f, 14, 0.18f ); OneWing( w, k, side, main, cover, size*0.68f, -44, 0.9f ); }
		if ( w->Wing==21 ) OneWing( w, k, side, main, cover, size*0.64f, -48, 1 );
		OneWing( w, k, side, main, cover, size, 0, 1 );
	}
	static const float gilt[3] = { 1, 0.8f, 0.3f }, ember[3] = { 1, 0.5f, 0.1f };
	if ( w->Wing==17 ) {						// the seraph's crest of gold between the shoulders
		V3 c = Add( back, Add( Mul( V( w->Behind ), 4*A.S ), Mul( V( w->Spine ), 12*A.S ) ) );
		Face( c, 16*size, 16*size, FX_GLOW, gilt, 0.35f );
		V3 up = V( w->Spine ), side = V( w->Side );
		for ( int i=-2; i<=2; i++ ) {				// five points of light standing as a crest
			V3 u = Add( Mul( up, cosf( i*0.5f ) ), Mul( side, sinf( i*0.5f ) ) ), x = Add( Mul( side, cosf( i*0.5f ) ), Mul( up, -sinf( i*0.5f ) ) );
			float len = ( i==0 ? 9.0f : i*i==1 ? 6.5f : 5.0f )*size*A.S;
			Quad( Add( c, Mul( u, len ) ), Mul( x, 1.5f*size*A.S ), Mul( u, len ), FX_CRYSTAL, gilt, A.Alpha );
		}
		Face( c, 4*size, 4*size, FX_CRYSTAL, ember, 1 );
	}
	if ( w->Wing==22 ) {						// the flame of the relic, floating between the two arms
		V3 c = Add( back, Add( Mul( V( w->Behind ), 4*A.S ), Mul( V( w->Spine ), ( 27 + sinf( A.T*2 ) )*size*A.S ) ) );
		Face( c, 10, 10, FX_GLOW, ember, 0.7f );
		Stand( Add( c, Vec( 0, -3*A.S, 0 ) ), 3.4f, 7, FX_FLAME, ember, 1, 2.6f );
		Face( c, 2.6f, 4.0f, FX_CRYSTAL, gilt, 1 );
	}
	int n = A.bLight ? 0 : ( k.Spark ? 7 : 0 ) + 3*lv;
	for ( int i=0; i<n; i++ ) {								// what drifts down from them, and motes that rise as they are strengthened
		int mote = i>=7 || !k.Spark;
		float p = A.T*( 0.16f + 0.12f*Rnd( i, 1 ) ) + Rnd( i, 2 ); p -= floorf( p );
		float side = ( i&1 ? 1 : -1 )*( 8 + 30*Rnd( i, 4 ) )*size;
		V3 c = Add( back, Add( Mul( V( w->Side ), side*A.S ), Mul( V( w->Behind ), ( 8 + 8*Rnd( i, 5 ) )*A.S ) ) );
		c.y += ( mote ? p*40 - 14 : 14 - p*38 )*A.S;
		float f = sinf( p*3.1416f )*0.9f;
		if ( mote || k.Spark==FX_GLOW ) { float m = mote ? 1.1f + 0.16f*lv : 1.6f; Face( c, m, m, FX_GLOW, shine, f ); }
		else if ( k.Spark==FX_MIST ) Face( c, 9, 7, FX_MIST, shine, f*0.4f );
		else FaceTurned( c, 2.4f, 2.4f, sinf( A.T*1.4f + i )*1.2f, k.Spark, main, f );
	}
	static const float gold[3] = { 1, 0.84f, 0.4f };		// one golden feather for each form with its ten: they turn as they rise
	n = A.bLight || w->Feathers<=0 ? 0 : 1 + ( w->Feathers-1 )/10;
	for ( int i=0; i<n && i<8; i++ ) {
		float p = A.T*( 0.1f + 0.04f*Rnd( i, 11 ) ) + Rnd( i, 12 ); p -= floorf( p );
		float turn = p*6.2832f + i*2.4f, r = ( 13 + 9*Rnd( i, 13 ) )*size*A.S;
		V3 c = Add( back, Add( Mul( V( w->Side ), cosf( turn )*r ), Mul( V( w->Behind ), ( 5 + 5*sinf( turn ) )*A.S ) ) );
		c.y += ( p*46 - 20 )*A.S;
		FaceTurned( c, 2.7f, 2.7f, sinf( A.T*1.3f + i*1.7f )*0.8f - 0.4f, FX_FEATHER, gold, sinf( p*3.1416f ) );
	}
	s_Glow = 0;
	s_Light[0] = s_Light[1] = s_Light[2] = 1;
}

// The wings' solid pieces, handed to the shadow map with the characters' triangles (ptgfx_shadow.cpp). Those are on the
// screen, as the engine sends them, and so are these
void PtGfx_WingShadow( const PtWeatherScene *s, const PtAura *w )
{
	const PtShadowState &S = g_PtShadow;
	if ( !S.bFrame || S.Role!=PTSHADOW_CASTER || !S.bCamera || w->Wing<1 || w->Wing>PTWING_KINDS ) return;
	if ( s->ProjW==0 || s->ProjH==0 || s->CenterX<=0 || s->CenterY<=0 ) return;
	const WingLook &k = s_Wing[w->Wing-1];
	s_nVerts = 0;
	A.Foot = Vec( (float)( w->Pos[0] - s->Cam[0] ), (float)( w->Pos[1] - s->Cam[1] ), (float)( w->Pos[2] - s->Cam[2] ) );
	A.S = w->Scale; A.Alpha = 1; A.bLight = TRUE; A.T = s->Time + w->Phase;
	W.bCast = TRUE;
	for ( int i=-1; i<=1; i+=2 ) OneWing( w, k, (float)i, k.Main, k.Cover, 0.88f, 0, 1 );
	W.bCast = FALSE;
	static float out[AU_VERTS*4];
	int n = 0;
	for ( int i=0; i+2<s_nVerts; i+=3 ) {
		float *o = out + n*4; int ok = TRUE;
		for ( int v=0; v<3; v++, o+=4 ) {
			const V3 &p = s_Verts[i+v].p;
			float x = p.x*s->Rot[0] + p.y*s->Rot[3] + p.z*s->Rot[6], y = p.x*s->Rot[1] + p.y*s->Rot[4] + p.z*s->Rot[7], z = p.x*s->Rot[2] + p.y*s->Rot[5] + p.z*s->Rot[8];
			if ( z<8 ) { ok = FALSE; break; }
			o[0] = s->CenterX*( 1 + s->ProjW*x/z ); o[1] = s->CenterY*( 1 - s->ProjH*y/z ); o[2] = 0; o[3] = 1/z;
		}
		if ( ok ) n += 3;
	}
	s_nVerts = 0;
	if ( n ) PtShadow_Capture( (const BYTE *)out, n, 16, -1, 0 );
}

// The VIP mark: a crown over the head in the level's colour and a ring round the feet; Prata and Ouro with sparks
static void VipMark( const PtAura *w )
{
	static const float col[3][3] = { { 0.95f, 0.52f, 0.22f }, { 0.82f, 0.9f, 1 }, { 1, 0.78f, 0.2f } };
	const int v = w->Vip;
	if ( v<1 || v>3 ) return;
	const float *c = col[v-1], t = A.T, body = A.H/A.S;
	float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
	V3 side = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right, deep = Vec( -side.z*0.995f, 0.1f, side.x*0.995f );
	float r = 15*A.S*A.Wide;
	Quad( Add( A.Foot, Vec( 0, 1.5f, 0 ) ), Mul( side, r ), Mul( deep, r ), FX_HALO, c, 0.9f*A.Alpha );
	V3 over = Add( A.Foot, Vec( 0, A.H + ( 24 + sinf( t*1.8f )*0.8f )*A.S, 0 ) );
	Face( over, 9, 7, FX_GLOW, c, 0.45f );
	Face( over, 5.5f + 0.6f*v, 5.5f + 0.6f*v, FX_CROWN, c, 1 );
	if ( v>=2 ) Rise( v==3 ? 10 : 5, 0.22f, 15, body*0.8f, 1.4f, FX_STAR, c, 0.9f );
}

void PtGfx_AuraDraw( const PtWeatherScene *s, const PtAura *auras, int n )
{
	PtSurface *rt = g_PtGL.pRenderTarget;
	if ( !s || !rt || n<=0 || s->ProjW==0 || s->ProjH==0 || s->CenterX<=0 || s->CenterY<=0 ) return;
	if ( !Init() ) return;

	s_nVerts = 0;
	A.Right = Vec( s->Rot[0], s->Rot[3], s->Rot[6] );
	A.Up = Vec( s->Rot[1], s->Rot[4], s->Rot[7] );
	const float camZ[3] = { s->Rot[2], s->Rot[5], s->Rot[8] };
	for ( int i=n-1; i>=0; i-- ) {				// they come nearest first: drawn from the far ones
		const PtAura *w = auras + i;
		A.Foot = Vec( (float)( w->Pos[0] - s->Cam[0] ), (float)( w->Pos[1] - s->Cam[1] ), (float)( w->Pos[2] - s->Cam[2] ) );
		A.S = w->Scale; A.H = w->Height; A.Wide = w->Wide; A.Alpha = w->Alpha; A.bLight = w->bLight;
		A.T = s->Time + w->Phase;
		Wings( w, camZ );
		s_Glow = w->Kind>=10 ? 0 : w->AuraLevel*0.2f;
		Build( w );
		s_Glow = 0;
		Love( w );
		VipMark( w );
	}
	if ( !s_nVerts ) return;
	PtGfx_Flush();

	glBindVertexArray( s_VAO );
	PtGfx_ScissorToViewport();
	if ( s->ClipHalfH>0 && s->ClipHalfH<s->CenterY ) {			// the engine's own top/bottom clipping
		glEnable( GL_SCISSOR_TEST );
		PtGfx_Scissor( 0, (int)( s->CenterY - s->ClipHalfH ), rt->Width(), (int)( 2*s->ClipHalfH ) );
	}
	glDisable( GL_CULL_FACE );
	glEnable( GL_DEPTH_TEST );
	glDepthFunc( GL_LEQUAL );
	glDepthMask( GL_FALSE );
	glEnable( GL_BLEND );
	glBlendFunc( GL_ONE, GL_ONE_MINUS_SRC_ALPHA );				// colours already multiplied: light (alpha 0) and paint in one call
	glColorMask( 1, 1, 1, 0 );
	glUseProgram( s_Prog );
	glUniformMatrix3fv( s_uRot, 1, GL_FALSE, s->Rot );
	glUniform4f( s_uProj, s->ProjW, s->ProjH, s->CenterX, s->CenterY );
	glUniform2f( s_uZQ, s->DepthQ1, s->DepthQ2 );
	glUniform2f( s_uScreen, (float)rt->Width(), (float)rt->Height() );
	glUniform1f( s_uTime, s->Time );
	const PtWeatherState &wx = g_PtWeather;
	if ( wx.bLook ) { glUniform3f( s_uTint, wx.Tint[0], wx.Tint[1], wx.Tint[2] ); glUniform4f( s_uFog, wx.Fog[0], wx.Fog[1], wx.Fog[2], wx.Density ); }
	else { glUniform3f( s_uTint, 1, 1, 1 ); glUniform4f( s_uFog, 0, 0, 0, 0 ); }
	glBindBuffer( GL_ARRAY_BUFFER, s_VBO );
	glBufferData( GL_ARRAY_BUFFER, sizeof(AuVertex)*s_nVerts, s_Verts, GL_STREAM_DRAW );
	static const int size[4] = { 4, 4, 4, 3 }, ofs[4] = { 0, 16, 32, 48 };
	for ( int i=0; i<4; i++ ) {
		glEnableVertexAttribArray( i );
		glVertexAttribPointer( i, size[i], GL_FLOAT, GL_FALSE, sizeof(AuVertex), (void *)(size_t)ofs[i] );
	}
	glDrawArrays( GL_TRIANGLES, 0, s_nVerts );
	for ( int i=0; i<4; i++ ) glDisableVertexAttribArray( i );

	rt->m_bGPUNewer = TRUE;
	PtGfx_InvalidateDeviceState();
}

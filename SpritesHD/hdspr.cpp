// Sprites HD nas janelas (Alt+Q): respeita a escala do .act quando ela e menor que 1.
// Enderecos do NexusRO.exe "Novo hexed" (base 0x400000). Sem CRT.
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
extern "C" int _fltused = 0;
struct Clip { int x, y, spr, mirror; u32 color; float zx, zy; int angle, type; };
struct Img { short w, h, halfW, halfH; };
struct Desc { u8 ok, pad[3]; u8* bits; int pitch; int rest[20]; };
struct Tex; struct TexVt { void* f[4]; void ( __thiscall *Lock )( Tex*, Desc* ); void ( __thiscall *Unlock )( Tex* ); };
struct Tex { TexVt* vt; int format; };
struct Dc { void* vt; int w, h, a, b, c; u32* bits; u8 dirty; };

static __forceinline int Floor( float v ){ int i = (int)v; return (float)i > v ? i - 1 : i; }
static __forceinline float Min( float a, float b ){ return a < b ? a : b; }
static __forceinline float Max( float a, float b ){ return a > b ? a : b; }

// x, y: posicao final na janela; reduz por media de area (sem serrilhar) e mistura com o fundo
extern "C" void __cdecl HdBlit( Dc* dc, Tex* tex, const Img* im, const Clip* c, float x, float y, int sx, int sy ){
	if( !dc || !tex || !im || !dc->bits || im->w <= 0 || im->h <= 0 ) return;
	if( tex->format != 0 && tex->format != 1 ) return;
	Desc d; for( u32 i = 0; i < sizeof( d ) / 4; i++ ) ( (volatile u32*)&d )[i] = 0;
	tex->vt->Lock( tex, &d );
	if( !d.ok ) return;
	const float zx = c->zx * ( im->halfW + 1 ), zy = c->zy * ( im->halfH + 1 );
	const int x0 = Floor( x + 0.5f ), y0 = Floor( y + 0.5f );
	int dw = Floor( im->w * zx + 0.999f ), dh = Floor( im->h * zy + 0.999f );
	const int alphaFmt = tex->format == 1;
	const float ix = 1.0f / zx, iy = 1.0f / zy;
	dc->dirty = 1;
	for( int j = 0; j < dh; j++ ){
		const int py = y0 + j; if( py < 0 || py >= dc->h ) continue;
		const float t = j * iy, b = Min( t + iy, (float)im->h );
		for( int i = 0; i < dw; i++ ){
			const int px = x0 + i; if( px < 0 || px >= dc->w ) continue;
			float l = i * ix, r = Min( l + ix, (float)im->w );
			if( c->mirror ){ const float k = im->w - l; l = Max( im->w - ( i + 1 ) * ix, 0.0f ); r = k; }
			float R = 0, G = 0, B = 0, A = 0;
			for( int v = (int)t; v < im->h && (float)v < b; v++ ){
				const float hv = Min( (float)( v + 1 ), b ) - Max( (float)v, t ); if( hv <= 0 ) continue;
				const u16* row = (const u16*)( d.bits + ( v + sy ) * d.pitch ) + sx;
				for( int u = (int)l; u < im->w && (float)u < r; u++ ){
					const float hu = Min( (float)( u + 1 ), r ) - Max( (float)u, l ); if( hu <= 0 ) continue;
					const u32 p = row[u]; float a, w; int cr, cg, cb;
					if( alphaFmt ){ a = ( p >> 12 ) * ( 1.0f / 15.0f ); cr = ( p >> 4 ) & 0xF0; cg = p & 0xF0; cb = ( p << 4 ) & 0xF0; }
					else{ a = ( p & 0x8000 ) ? 1.0f : 0.0f; cr = ( p >> 7 ) & 0xF8; cg = ( p >> 2 ) & 0xF8; cb = ( p << 3 ) & 0xF8; }
					if( a <= 0 ) continue;
					w = a * hu * hv; A += w; R += cr * w; G += cg * w; B += cb * w;
				}
			}
			const float n = 1.0f / ( ix * iy ); A *= n; if( A < 0.01f ) continue;
			R *= n; G *= n; B *= n; if( A > 0.97f ){ const float k = 1.0f / A; R *= k; G *= k; B *= k; A = 1.0f; }
			u32* o = dc->bits + py * dc->w + px; const u32 q = *o; const float e = 1.0f - A;
			const int nr = (int)( ( ( q >> 16 ) & 255 ) * e + R + 0.5f ), ng = (int)( ( ( q >> 8 ) & 255 ) * e + G + 0.5f ), nb = (int)( ( q & 255 ) * e + B + 0.5f );
			*o = ( alphaFmt ? 0u : 0xFF000000u ) | ( nr > 255 ? 255 : nr ) << 16 | ( ng > 255 ? 255 : ng ) << 8 | ( nb > 255 ? 255 : nb );
		}
	}
	tex->vt->Unlock( tex );
}
// ebp = quadro de 0x7ABCA0
extern "C" void __cdecl HdLayer( u8* f ){
	int* self = *(int**)( f - 0x10 ); const Clip* c = *(const Clip**)( f - 0x24 );
	const float u = *(float*)( f - 0x74 ), v = *(float*)( f - 0x70 );
	HdBlit( *(Dc**)( self[1] + 0x24 ), *(Tex**)( f - 0x28 ), *(const Img**)( f - 0x18 ), c,
		self[2] + *(int*)( f - 0x2C ) + c->x * c->zx, self[3] + *(int*)( f - 0x20 ) + c->y * c->zy, (int)( u * 256.0f ), (int)( v * 256.0f ) );
}
extern "C" int __cdecl HdWanted( const Clip* c ){ return c->zx > 0.05f && c->zx < 0.999f && c->zy > 0.05f && c->zy < 0.999f; }
// desvio em 0x7AC40F (mov edi,[ebp-10h]; xor ecx,ecx)
extern "C" __declspec( naked, dllexport ) void LayerStub(){
	__asm{
		push dword ptr [ebp-24h]
		call HdWanted
		add esp, 4
		test eax, eax
		jz orig
		push ebp
		call HdLayer
		add esp, 4
		mov eax, 7AC4B5h
		jmp eax
	orig:
		mov edi, [ebp-10h]
		xor ecx, ecx
		mov eax, 7AC414h
		jmp eax
	}
}
// no lugar de GetClip (0x70D8B0) no encaixe: corpo reduzido conta como escala 1
static Clip g_one = { 0, 0, -1, 0, 0xFFFFFFFF, 1.0f, 1.0f, 0, 0 };
typedef Clip* ( __thiscall *FnClip )( void*, int );
extern "C" __declspec( dllexport ) Clip* __fastcall AnchorClip( void* motion, void*, int i ){
	Clip* c = ( (FnClip)0x70D8B0 )( motion, i ); return HdWanted( c ) ? &g_one : c;
}

// Mapa: o cliente divide o encaixe do chapeu pela escala, mas esquece da cabeca (0x7D84C0 e 0x7D69A0).
extern "C" void __cdecl HeadFix( int* ox, int* oy, const Clip* c ){
	if( c && c->zx == 0.5f && c->zy == 0.5f ){ *ox *= 2; *oy *= 2; }
}
extern "C" __declspec( naked, dllexport ) void HeadStubA(){ // 0x7D923C
	__asm{
		pushad
		push dword ptr [ebp-0ACh]
		lea eax, [ebp-68h]
		push eax
		lea eax, [ebp-64h]
		push eax
		call HeadFix
		add esp, 12
		popad
		cmp byte ptr [ebp-69h], 1
		je skip
		push 7D9246h
		ret
	skip:
		push 7D9816h
		ret
	}
}
extern "C" __declspec( naked, dllexport ) void HeadStubB(){ // 0x7D7AB0
	__asm{
		pushad
		push dword ptr [ebp-100h]
		lea eax, [ebp-0BCh]
		push eax
		lea eax, [ebp-0B8h]
		push eax
		call HeadFix
		add esp, 12
		popad
		cmp byte ptr [ebp-0A9h], 1
		je skip
		push 7D7ABDh
		ret
	skip:
		push 7D8133h
		ret
	}
}

// Mapa, jogador (0x5F7A70): corpo (0) e cabeca (1) em escala 0.5 recebem o deslocamento inteiro. ebp = quadro da rotina
extern "C" void __cdecl PlayerFix( u8* f ){
	const int part = *(int*)( f + 0xC ); if( part == 0 || part == 1 ) HeadFix( (int*)( f - 0x30 ), (int*)( f - 0x2C ), *(const Clip**)( f - 0x58 ) );
}
extern "C" __declspec( naked, dllexport ) void PlayerStub(){ // 0x5F7D1B
	__asm{
		pushad
		push ebp
		call PlayerFix
		add esp, 4
		popad
		mov ecx, [edi+3Ch]
		push 0
		push 5F7D20h
		ret
	}
}
// posicao da cabeca guardada no personagem (+4E4/+4E8)
extern "C" void __cdecl HeadPos( const u8* self, u8* chr, const Clip* c ){
	float x = (float)c->x, y = (float)c->y; if( c->zx == 0.5f && c->zy == 0.5f ){ x *= 0.5f; y *= 0.5f; }
	*(float*)( chr + 0x4E4 ) = x + *(int*)( self + 0x68 ); *(float*)( chr + 0x4E8 ) = y + *(int*)( self + 0x6C );
}
extern "C" __declspec( naked, dllexport ) void HeadPosStub(){ // 0x5F7E76
	__asm{
		pushad
		push dword ptr [ebp-58h]
		push esi
		push edi
		call HeadPos
		add esp, 12
		popad
		push 5F7E7Eh
		ret
	}
}

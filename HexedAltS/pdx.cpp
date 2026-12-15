// ======================================================================== Pokédex (Alt+J, janela de pet)
// Porta de ui.cpp (DrawPokedex, DrawPokedexRight), game.cpp (SubstitutePetWindow, HandleArenaSound, RequestPetArena, PetCommand).
// A janela é a UIPetInfoWnd (vtable 0x10109F0): o patch troca só as entradas dessa vtable (OnDraw e OnLBtnDown), então os
// outros tipos de janela não são afetados. Os dados do pet vêm da sessão do cliente; os da arena, dos pacotes ZC_SOUND
// "#pdx:<k>=<v>,..." (stub no laço de recv do cliente). Incluído por skillwnd.cpp depois de storage.cpp.
#include "pdxdados.h"

#define VT_PETINFO 0x10109F0u
#define FN_PET_BASE_LBTN ((FnLBtn)0x87F960) // OnLBtnDown original (arrasto do título e filhos)
#define PDX_RECV_RET 0xBFC0ADu               // depois do "lea ecx,[ebp-0x804]" no laço de recv do cliente
#define S_PET_NAME 0x15D4118u                // char[24]
#define S_PET_JOB 0x15D413Cu
#define S_PET_LEVEL 0x15D4140u
#define S_PET_HUNGER 0x15D4144u
#define S_PET_INTIMACY 0x15D4148u
#define S_PET_ACCESSORY 0x15D4150u
#define S_PLAYER_NAME 0x15DB2B8u             // char[24]
typedef void ( __thiscall *FnLBtn )( uptr self, int x, int y );

enum { PDX_W = 575, PDX_H = 490, PDX_LW = 287, PDX_R = 303, PDX_LCD_X = PDX_R + 19, PDX_LCD_Y = 61, PDX_LCD_W = 234, PDX_LCD_H = 236 };
enum { PDX_SCR_X = 46, PDX_SCR_Y = 109, PDX_SCR_W = 208, PDX_SCR_H = 206 };
enum { P_FEED = 1, P_TRICK, P_EGG, P_ACC, P_RENAME, P_PREV, P_NEXT, P_ARENA, P_ELEM };
#define LCD_C RGBC( 18, 70, 28 )
#define LCD_DIM RGBC( 40, 110, 52 )
#define LCD_LINE RGBC( 50, 140, 65 )

// ---------------------------------------------------------------- arena de pets (pacotes #pdx:)
struct Arena { int valid, accepted, job; u32 tick; int level, wins, tierWins, rebirths, mmr, rank, str, agi, vit, in, dex, luk, hp, aspd, atkMin, atkMax, matkMin, matkMax, hit, flee, def, mdef; };
static Arena g_arena, g_arenaNext;
typedef u32 ( __stdcall *FnTick2 )();
static u32 Now(){ return ( (FnTick2)P( IAT_GETTICKCOUNT ) )(); }

static void ArenaClear( Arena* a ){ u8* p = (u8*)a; for( unsigned i = 0; i < sizeof( Arena ); i++ ) p[i] = 0; }

static void ArenaKey( char k, const int* v ){
	Arena* n = &g_arenaNext;
	switch( k ){
		case 'x': ArenaClear( &g_arena ); g_arena.valid = 1; g_arena.job = v[0]; g_arena.tick = Now(); break;
		case 'c': ArenaClear( n ); n->job = v[0]; break;
		case 'a': n->level = v[0]; n->wins = v[1]; n->tierWins = v[2]; n->rebirths = v[3]; break;
		case 'm': n->mmr = v[0]; n->rank = v[1]; break;
		case 's': n->str = v[0]; n->agi = v[1]; n->vit = v[2]; break;
		case 'i': n->in = v[0]; n->dex = v[1]; n->luk = v[2]; break;
		case 'h': n->hp = v[0]; n->aspd = v[1]; break;
		case 'k': n->atkMin = v[0]; n->atkMax = v[1]; break;
		case 'g': n->matkMin = v[0]; n->matkMax = v[1]; break;
		case 't': n->hit = v[0]; n->flee = v[1]; break;
		case 'd': n->def = v[0]; n->mdef = v[1]; break;
		case 'e': if( n->job == v[0] ){ n->valid = n->accepted = 1; n->tick = Now(); g_arena = *n; } break;
	}
}

// até 4 inteiros "a,b,c,d" dentro de [s, end)
static int ParseInts( const u8* s, const u8* end, int* v ){
	int n = 0;
	while( n < 4 ){
		int neg = 0, x = 0;
		if( s < end && *s == '-' ){ neg = 1; s++; }
		if( s >= end || *s < '0' || *s > '9' ) break;
		while( s < end && *s >= '0' && *s <= '9' && x < 100000000 ){ x = x * 10 + ( *s - '0' ); s++; }
		v[n++] = neg ? -x : x;
		if( s < end && *s == ',' ) s++; else break;
	}
	return n;
}

// procura ZC_SOUND (0x01D3) "#pdx:k=..." no que o recv acabou de entregar
static int g_dbgCalls, g_dbgMatch, g_dbgSound, g_dbgLen;
static void QuestScan( const u8* b, int n );
static void __stdcall PdxScan( const u8* buf, int len ){
	if( len > 0 && len <= 0x1000 ) QuestScan( buf, len );
	g_dbgCalls++; g_dbgLen = len;
	for( int i = 0; i + 1 < len; i++ ) if( buf[i] == 0xD3 && buf[i + 1] == 0x01 ) g_dbgSound++;
	if( len < 27 || len > 0x1000 ) return;
	for( int i = 0; i + 26 <= len; i++ ){
		if( buf[i] != 0xD3 || buf[i + 1] != 0x01 ) continue;
		const u8* nm = buf + i + 2;
		if( nm[0] != '#' || nm[1] != 'p' || nm[2] != 'd' || nm[3] != 'x' || nm[4] != ':' || nm[6] != '=' ) continue;
		int v[4] = { 0, 0, 0, 0 };
		ParseInts( nm + 7, nm + 24, v );
		g_dbgMatch++;
		ArenaKey( (char)nm[5], v );
		i += 25;
	}
}

// logo depois do recv do laço de rede do cliente: eax = bytes lidos, buffer em [ebp-0x804]
extern "C" __declspec( dllexport ) __declspec( naked ) void PdxRecvStub(){
	__asm{
		pushad
		push eax
		lea ecx, [ebp - 0x804]
		push ecx
		call PdxScan
		popad
		lea ecx, [ebp - 0x804]
		push PDX_RECV_RET
		ret
	}
}

// ---------------------------------------------------------------- dados do pet e textos
struct PetNow { int valid, job, level, hunger, intimacy, accessory; char name[25]; };
static void ReadPet( PetNow* p ){
	p->valid = 0;
	if( !Ok( S_PET_NAME, 24 ) ) return;
	const char* n = (const char*)S_PET_NAME;
	int i = 0;
	for( ; i < 24 && n[i]; i++ ) p->name[i] = n[i];
	p->name[i] = 0;
	p->job = I( S_PET_JOB ); p->level = I( S_PET_LEVEL ); p->hunger = I( S_PET_HUNGER ); p->intimacy = I( S_PET_INTIMACY );
	p->accessory = I( S_PET_ACCESSORY );
	p->valid = p->name[0] != 0 && p->job != 0;
}

static const char* HungerText( int h ){ return h <= 10 ? "Muito faminto" : h <= 25 ? "Faminto" : h <= 75 ? "Normal" : h <= 90 ? "Satisfeito" : "Cheio"; }
static const char* LoyaltyText( int i ){ return i <= 100 ? "Estranho" : i <= 250 ? "T\xEDmido" : i <= 750 ? "Neutro" : i <= 910 ? "Cordial" : "Leal"; }
static const char* RankName( int r ){ switch( r ){ case 1: return "Bronze"; case 2: return "Prata"; case 3: return "Ouro"; case 4: return "Platina"; default: return r >= 5 ? "Diamante" : "-"; } }

enum { ELE_N = 10 };
static const char* ELE_NAME[ELE_N] = { "Neutro", "\xC1gua", "Terra", "Fogo", "Vento", "Veneno", "Sagrado", "Sombrio", "Fantasma", "Maldito" };
static const u32 ELE_COLOR[ELE_N] = { RGBC( 190, 190, 190 ), RGBC( 50, 120, 230 ), RGBC( 150, 95, 45 ), RGBC( 230, 60, 35 ), RGBC( 120, 230, 200 ),
	RGBC( 150, 60, 190 ), RGBC( 255, 235, 120 ), RGBC( 50, 40, 70 ), RGBC( 210, 180, 255 ), RGBC( 90, 70, 60 ) };

// texto com contorno de 1 px (o cliente não tem): quatro cópias deslocadas na cor do contorno e a principal por cima
static void TextOutl( uptr w, int x, int y, const char* s, int height, u32 color, u32 outline, int align ){
	Text( w, x - 1, y, s, height, outline, 0, align, 0 ); Text( w, x + 1, y, s, height, outline, 0, align, 0 );
	Text( w, x, y - 1, s, height, outline, 0, align, 0 ); Text( w, x, y + 1, s, height, outline, 0, align, 0 );
	Text( w, x, y, s, height, color, 0, align, 0 );
}

struct PHit { int x, y, w, h, local; };
static PHit g_pdxHits[12];
static int g_pdxNHits, g_pdxPage;
static uptr g_pdxWnd;
static u32 g_pdxAsked, g_pdxLast;

static void PHitAdd( int x, int y, int w, int h, int local ){
	if( g_pdxNHits < 12 ){ PHit* t = &g_pdxHits[g_pdxNHits++]; t->x = x; t->y = y; t->w = w; t->h = h; t->local = local; }
}

// pede os dados da arena: chat "<nome> : @pokedex" (CZ_REQUEST_CHAT 0x00F3; o servidor responde por pacotes de som)
static void RequestArena(){
	if( !Ok( S_PLAYER_NAME, 24 ) ) return;
	const char* n = (const char*)S_PLAYER_NAME;
	u8 p[64];
	int len = 4;
	for( int i = 0; i < 24 && n[i]; i++ ) p[len++] = (u8)n[i];
	if( len == 4 ) return;
	const char* tail = " : @pokedex";
	for( int i = 0; tail[i]; i++ ) p[len++] = (u8)tail[i];
	p[len++] = 0;
	p[0] = 0xF3; p[1] = 0x00; p[2] = (u8)len; p[3] = 0;
	SendPkt( p, len );
}

// ---------------------------------------------------------------- janela: tamanho e filhos
static char g_dbgKids[900];
static int g_dbgKidsDone;
static void DbgKids( uptr w ){
	if( g_dbgKidsDone ) return;
	g_dbgKidsDone = 1;
	char* d = g_dbgKids;
	uptr head = P( w + 0x50 );
	if( !Ok( head, 8 ) ) return;
	uptr node = P( head );
	for( int i = 0; i < 40 && node && node != head && Ok( node, 12 ) && d < g_dbgKids + 760; i++ ){
		uptr c = P( node + 8 );
		d = CatInt( d, i ); *d++ = ':';
		if( Ok( c, 0xF0 ) ){
			{ static const char H[] = "0123456789ABCDEF"; u32 v = P( c ); for( int h = 28; h >= 0; h -= 4 ) *d++ = H[( v >> h ) & 15]; *d++ = ' '; }
			d = CatInt( d, I( c + 0x1C ) ); *d++ = ','; d = CatInt( d, I( c + 0x20 ) ); *d++ = ' ';
			d = CatInt( d, I( c + 0x14 ) ); *d++ = 'x'; d = CatInt( d, I( c + 0x18 ) ); *d++ = ' ';
			const char* img = StdStr( c + 0xBC );
			if( img ){ const char* b = img; for( const char* q = img; *q; q++ ) if( *q == '\\' ) b = q + 1; for( int k = 0; b[k] && k < 28; k++ ) *d++ = b[k]; }
		}
		*d++ = ' '; *d++ = '|'; *d++ = ' '; *d = 0;
		node = P( node );
	}
}

static void PdxLayout( uptr w ){
	if( I( w + 0x14 ) != PDX_W || I( w + 0x18 ) != PDX_H ){ if( !ResizeSurface( w, PDX_W, PDX_H ) ) return; }
	// ficam: fechar (a lente azul do fundo), renomear e o campo do nome (nativos: o cliente guarda o nome e envia a troca).
	// A lista de comandos (0x1009758 + seta) sai: alimentar/brincar/ovo/acessório são botões nossos
	Keep keep[5];
	for( int i = 0; i < 5; i++ ) keep[i].only = 0;
	keep[0].vt = 0; keep[0].image = "close"; keep[0].x = 23; keep[0].y = 16; keep[0].w = 48; keep[0].h = 48;
	keep[1].vt = 0; keep[1].image = "transp48"; keep[1].x = 23; keep[1].y = 16; keep[1].w = 48; keep[1].h = 48;
	keep[2].vt = 0; keep[2].image = "btn_rewrite"; keep[2].x = 61; keep[2].y = 324; keep[2].w = 26; keep[2].h = 26;
	keep[3].vt = 0; keep[3].image = "transp26"; keep[3].x = 61; keep[3].y = 324; keep[3].w = 26; keep[3].h = 26;
	keep[4].vt = 0x1008AE4; keep[4].image = 0; keep[4].x = 66; keep[4].y = 295; keep[4].w = 144; keep[4].h = 16;
	LayoutChildren( w, keep, 5 );
	// fechar e renomear ficam invisíveis (o fundo já desenha a lente e o botão): imagem transparente nos três estados
	uptr head = P( w + 0x50 );
	if( !Ok( head, 8 ) ) return;
	uptr node = P( head );
	for( int i = 0; i < 64 && node && node != head && Ok( node, 12 ); i++ ){
		uptr c = P( node + 8 );
		if( Ok( c, 0xF0 ) && P( c ) == 0x1009910u ){
			const char* img = StdStr( c + 0xBC );
			const char* nm = 0;
			if( img && Has( img, "close" ) ) nm = "transp48.bmp";
			else if( img && Has( img, "btn_rewrite" ) ) nm = "transp26.bmp";
			if( nm ){
				char a[200]; Cat( Cat( a, CODEX_DIR ), nm );
				for( int st = 0; st < 5; st++ ) FN_SET_IMAGE( c, a, st, 0 );
			}
		}
		node = P( node );
	}
}

// ---------------------------------------------------------------- tela da direita (arena / elementos)
static void NumStr( char* d, int v ){ CatInt( d, v ); }

static void Pair( uptr w, int sx, int col, int yy, const char* label, const char* value ){
	int cx = sx + 8 + col * 116;
	Text( w, cx, yy, label, FONT_H, LCD_DIM, 0, LEFT, 0 );
	Text( w, cx + 104, yy, value, FONT_H, LCD_C, 0, RIGHT, 0 );
}
static void PairN( uptr w, int sx, int col, int yy, const char* label, int v ){ char b[16]; NumStr( b, v ); Pair( w, sx, col, yy, label, b ); }
static void PairR( uptr w, int sx, int col, int yy, const char* label, int a, int b2 ){ char b[32]; char* e = CatInt( b, a ); *e++ = '~'; CatInt( e, b2 ); Pair( w, sx, col, yy, label, b ); }

static void LcdTitle( uptr w, int sx, int sy, const char* t, const char* right ){
	Text( w, sx + 8, sy + 6, t, 14, LCD_C, 0, LEFT, 0 );
	if( right && right[0] ) Text( w, sx + PDX_LCD_W - 8, sy + 8, right, FONT_H, LCD_C, 0, RIGHT, 0 );
	Fill( w, sx + 6, sy + 24, PDX_LCD_W - 12, 1, LCD_LINE );
}
static void LcdCenter( uptr w, int sx, const char* t, int yy ){ Text( w, sx + PDX_LCD_W / 2, yy, t, FONT_H, LCD_C, 0, CENTER, PDX_LCD_W - 20 ); }

static const PetEle* FindEle( int job ){
	for( int i = 0; ELE_PET[i].job; i++ ) if( ELE_PET[i].job == job ) return &ELE_PET[i];
	return 0;
}

// lista "elemento N%" em duas colunas
static void EleList( uptr w, int sx, int* yy, const char* head, const int* ele, const int* val, int n ){
	Text( w, sx + 8, *yy, head, FONT_H, LCD_C, 0, LEFT, 0 );
	*yy += 15;
	if( n == 0 ){ Text( w, sx + 16, *yy, "Nenhum", FONT_H, LCD_DIM, 0, LEFT, 0 ); *yy += 15; }
	for( int i = 0; i < n; i++ ){
		int cx = sx + 16 + ( i % 2 ) * 110;
		Fill( w, cx, *yy + 3, 8, 8, ELE_COLOR[ele[i]] );
		char b[32]; char* e = Cat( b, ELE_NAME[ele[i]] ); *e++ = ' '; e = CatInt( e, val[i] ); *e++ = '%'; *e = 0;
		Text( w, cx + 12, *yy, b, FONT_H, LCD_DIM, 0, LEFT, 0 );
		if( i % 2 == 1 || i + 1 == n ) *yy += 14;
	}
	*yy += 5;
}

static void SortDesc( int* ele, int* val, int n, int desc ){
	for( int i = 1; i < n; i++ ){
		int e = ele[i], v = val[i], j = i - 1;
		while( j >= 0 && ( desc ? val[j] < v : val[j] > v ) ){ ele[j + 1] = ele[j]; val[j + 1] = val[j]; j--; }
		ele[j + 1] = e; val[j + 1] = v;
	}
}

static void PaintRight( uptr w, const PetNow* pet ){
	const int sx = PDX_LCD_X, sy = PDX_LCD_Y;
	u32 now = Now();
	if( pet->valid && ( g_pdxAsked == 0 || ( ( g_arena.job != pet->job || now - g_arena.tick > 15000 ) && now - g_pdxAsked > 5000 ) ) ){
		g_pdxAsked = now;
		RequestArena();
	}
	if( !pet->valid ){
		LcdTitle( w, sx, sy, g_pdxPage == 0 ? "ARENA DE PETS" : "ELEMENTOS", 0 );
		LcdCenter( w, sx, "Nenhum pet por perto.", sy + PDX_LCD_H / 2 - 6 );
	}else if( g_pdxPage == 0 ){
		const Arena* ar = &g_arena;
		int ready = ar->valid && ar->job == pet->job;
		LcdTitle( w, sx, sy, "ARENA DE PETS", ready && ar->accepted ? RankName( ar->rank ) : 0 );
		if( !ready ) LcdCenter( w, sx, "Carregando...", sy + PDX_LCD_H / 2 - 6 );
		else if( !ar->accepted ){
			LcdCenter( w, sx, "Este pet n\xE3o participa", sy + PDX_LCD_H / 2 - 14 );
			LcdCenter( w, sx, "da Arena de Pets.", sy + PDX_LCD_H / 2 );
		}else{
			const int L = 15;
			int yy = sy + 31;
			PairN( w, sx, 0, yy, "N\xEDvel", ar->level );   PairN( w, sx, 1, yy, "Renasc.", ar->rebirths ); yy += L;
			PairN( w, sx, 0, yy, "MMR", ar->mmr );          PairN( w, sx, 1, yy, "Vit\xF3rias", ar->wins );   yy += L;
			PairN( w, sx, 1, yy, "No tier", ar->tierWins );                                               yy += L + 3;
			Fill( w, sx + 6, yy - 3, PDX_LCD_W - 12, 1, LCD_LINE );
			PairN( w, sx, 0, yy, "FOR", ar->str );          PairN( w, sx, 1, yy, "AGI", ar->agi );          yy += L;
			PairN( w, sx, 0, yy, "VIT", ar->vit );          PairN( w, sx, 1, yy, "INT", ar->in );           yy += L;
			PairN( w, sx, 0, yy, "DES", ar->dex );          PairN( w, sx, 1, yy, "SOR", ar->luk );          yy += L + 3;
			Fill( w, sx + 6, yy - 3, PDX_LCD_W - 12, 1, LCD_LINE );
			PairN( w, sx, 0, yy, "HP", ar->hp );            PairN( w, sx, 1, yy, "ASPD", ar->aspd );        yy += L;
			PairR( w, sx, 0, yy, "ATQ", ar->atkMin, ar->atkMax ); PairR( w, sx, 1, yy, "ATQM", ar->matkMin, ar->matkMax ); yy += L;
			PairN( w, sx, 0, yy, "PRE", ar->hit );          PairN( w, sx, 1, yy, "ESQ", ar->flee );         yy += L;
			PairN( w, sx, 0, yy, "DEF", ar->def );          PairN( w, sx, 1, yy, "DEFM", ar->mdef );
		}
	}else{
		const PetEle* pe = FindEle( pet->job );
		int ele = pe ? pe->ele : 0, lv = pe ? pe->lv : 1;
		if( ele < 0 || ele >= ELE_N ) ele = 0;
		if( lv < 1 || lv > 4 ) lv = 1;
		char right[24]; char* e = Cat( right, ELE_NAME[ele] ); *e++ = ' '; CatInt( e, lv );
		LcdTitle( w, sx, sy, "ELEMENTOS", right );
		Fill( w, sx + PDX_LCD_W - 8 - TextW( w, right, StrLen( right ), FONT_H, 0 ) - 12, sy + 10, 8, 8, ELE_COLOR[ele] );
		int weakE[ELE_N], weakV[ELE_N], resE[ELE_N], resV[ELE_N], strE[ELE_N], strV[ELE_N], nw = 0, nr = 0, ns = 0;
		for( int a = 0; a < ELE_N; a++ ){
			int v = ELE_ATTR[lv - 1][a][ele];    // dano que o pet recebe de um ataque do elemento a
			if( v > 100 ){ weakE[nw] = a; weakV[nw++] = v; } else if( v < 100 ){ resE[nr] = a; resV[nr++] = v; }
			int o = ELE_ATTR[0][ele][a];         // dano do ataque do pet num alvo nível 1 do elemento a
			if( o > 100 ){ strE[ns] = a; strV[ns++] = o; }
		}
		SortDesc( weakE, weakV, nw, 1 ); SortDesc( strE, strV, ns, 1 ); SortDesc( resE, resV, nr, 0 );
		int yy = sy + 30;
		EleList( w, sx, &yy, "Ponto fraco (recebe mais dano):", weakE, weakV, nw );
		EleList( w, sx, &yy, "Ponto forte (causa mais dano):", strE, strV, ns );
		EleList( w, sx, &yy, "Resistente a (recebe menos):", resE, resV, nr );
	}
	// setas e botões das páginas
	PHitAdd( PDX_R + 16, 338, 40, 26, P_PREV ); PHitAdd( PDX_R + 62, 338, 40, 26, P_NEXT );
	PHitAdd( PDX_R + 16, 384, 116, 32, P_ARENA ); PHitAdd( PDX_R + 140, 384, 116, 32, P_ELEM );
	TextOutl( w, PDX_R + 16 + 58, 393, "ARENA", FONT_H, g_pdxPage == 0 ? RGBC( 255, 255, 255 ) : RGBC( 255, 230, 200 ), g_pdxPage == 0 ? RGBC( 120, 50, 10 ) : RGBC( 170, 90, 30 ), CENTER );
	TextOutl( w, PDX_R + 140 + 58, 393, "ELEMENTOS", FONT_H, g_pdxPage == 1 ? RGBC( 255, 255, 255 ) : RGBC( 255, 230, 200 ), g_pdxPage == 1 ? RGBC( 120, 50, 10 ) : RGBC( 170, 90, 30 ), CENTER );
	// LED da página atual
	Fill( w, PDX_R + ( g_pdxPage == 0 ? 21 : 41 ), 313, 10, 10, RGBC( 250, 250, 250 ) );
}

// ---------------------------------------------------------------- desenho
static void PaintPdx( uptr self ){
	u32 now = Now();
	if( now - g_pdxLast > 1000 ) g_pdxAsked = 0; // janela reaberta: pede os dados da arena de novo
	g_pdxLast = now;
	g_pdxWnd = self; g_pdxNHits = 0;
	PetNow pet;
	ReadPet( &pet );
	Img( self, 0, 0, "pokedex.bmp" );
	const int sx = PDX_SCR_X, sy = PDX_SCR_Y;
	if( pet.valid ){
		TextOutl( self, sx + 8, sy + 6, pet.name, 14, RGBC( 255, 255, 255 ), RGBC( 30, 30, 34 ), LEFT );
		{ char b[16]; CatInt( Cat( b, "Nv. " ), pet.level ); TextOutl( self, sx + PDX_SCR_W - 8, sy + 8, b, FONT_H, RGBC( 255, 230, 120 ), RGBC( 30, 30, 34 ), RIGHT ); }
		for( int i = 0; PETS[i].job; i++ ){
			if( PETS[i].job != pet.job ) continue;
			int ms = PETS[i].ms < 30 ? 30 : PETS[i].ms;
			int f = (int)( ( now / (u32)ms ) % (u32)PETS[i].frames );
			char path[48]; char* e = Cat( path, "pet\\" ); e = CatInt( e, pet.job ); *e++ = '_'; e = CatInt( e, f ); Cat( e, ".bmp" );
			const int areaH = PDX_SCR_H - 34;
			Img( self, sx + ( PDX_SCR_W - PETS[i].w ) / 2, sy + 26 + ( areaH - PETS[i].h ) / 2, path );
			break;
		}
	}else{
		Text( self, sx + PDX_SCR_W / 2, sy + PDX_SCR_H / 2 - 6, "Nenhum pet por perto.", FONT_H, RGBC( 210, 210, 210 ), 0, CENTER, 0 );
	}
	// campo do nome: a caixa de texto é a nativa (mostra o nome atual; edite e clique em Renomear); o fundo claro é nosso
	if( pet.valid ){
		Fill( self, 62, 292, 150, 22, RGBC( 230, 230, 235 ) );
		Fill( self, 63, 293, 148, 20, RGBC( 40, 40, 46 ) );
	}
	// visor verde: fome e lealdade
	if( pet.valid ){
		{ char b[40]; Cat( Cat( b, "Fome: " ), HungerText( pet.hunger ) ); Text( self, 80, 413, b, FONT_H, LCD_C, 0, LEFT, 94 ); }
		{ char b[40]; Cat( Cat( b, "Lealdade: " ), LoyaltyText( pet.intimacy ) ); Text( self, 80, 428, b, FONT_H, LCD_C, 0, LEFT, 94 ); }
		Fill( self, 80, 446, 92, 6, RGBC( 30, 110, 45 ) );
		int fw = pet.intimacy < 0 ? 0 : pet.intimacy > 1000 ? 92 : pet.intimacy * 92 / 1000;
		if( fw > 0 ) Fill( self, 80, 446, fw, 6, LCD_C );
	}
	// controles do pet (os cliques vêm de PdxLBtn)
	if( pet.valid ){
		const u32 W = RGBC( 255, 255, 255 ), R = RGBC( 110, 15, 20 );
		TextOutl( self, 96, 363, "Alimentar", FONT_H, W, R, CENTER ); PHitAdd( 72, 379, 48, 14, P_FEED );
		TextOutl( self, 154, 363, "Brincar", FONT_H, W, R, CENTER ); PHitAdd( 130, 379, 48, 14, P_TRICK );
		TextOutl( self, 45, 409, "Ovo", FONT_H, W, R, CENTER ); PHitAdd( 26, 369, 38, 38, P_EGG );
		TextOutl( self, 233, 452, "Acess\xF3rio", FONT_H, W, R, CENTER ); PHitAdd( 199, 381, 68, 68, P_ACC );
		TextOutl( self, 92, 331, "Renomear", FONT_H, RGBC( 90, 90, 95 ), RGBC( 240, 240, 240 ), LEFT ); // o botão é o nativo (btn_rewrite)
	}
	PaintRight( self, &pet );
#ifdef DEBUG_PDX
	{ char* q = g_dbgKids; int row = 0; while( *q && row < 12 ){ char ln[100]; int n = 0; while( *q && n < 90 && !( q[0] == ' ' && q[1] == '|' ) ) ln[n++] = *q++; ln[n] = 0; if( *q ) q += 3; Text( self, 4, 4 + row * 12, ln, 11, RGBC( 255, 255, 0 ), 0, LEFT, 0 ); row++; } }
	{ char b[64]; char* e = CatInt( Cat( b, "c=" ), g_dbgCalls ); e = CatInt( Cat( e, " m=" ), g_dbgMatch ); e = CatInt( Cat( e, " snd=" ), g_dbgSound ); e = CatInt( Cat( e, " len=" ), g_dbgLen ); Text( self, 330, 470, b, 11, RGBC( 255, 255, 255 ), 0, LEFT, 0 ); }
#endif
}

// ---------------------------------------------------------------- cliques
static void PdxClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down );
	s_down = down;
	if( !edge || g_pdxWnd != self ) return;
	for( int k = 0; k < g_pdxNHits; k++ ){
		const PHit* h = &g_pdxHits[k];
		if( x < h->x || x >= h->x + h->w || y < h->y || y >= h->y + h->h ) continue;
		u8 p[3] = { 0xA1, 0x01, 0 };
		switch( h->local ){
			case P_FEED: p[2] = 1; SendPkt( p, 3 ); break;   // CZ_COMMAND_PET: 1 alimentar, 2 brincar, 3 ovo, 4 acessório
			case P_TRICK: p[2] = 2; SendPkt( p, 3 ); break;
			case P_EGG: p[2] = 3; SendPkt( p, 3 ); break;
			case P_ACC: if( I( S_PET_ACCESSORY ) > 0 ){ p[2] = 4; SendPkt( p, 3 ); } break;
			case P_PREV: case P_NEXT: g_pdxPage ^= 1; Invalidate( self ); break;
			case P_ARENA: g_pdxPage = 0; Invalidate( self ); break;
			case P_ELEM: g_pdxPage = 1; Invalidate( self ); break;
		}
		return;
	}
}

// OnDraw da UIPetInfoWnd (entrada 20 da vtable)
extern "C" __declspec( dllexport ) void __fastcall PdxDraw( uptr self, void* ){
	PdxLayout( self );
	PaintPdx( self );
}

// atualização por quadro (entrada 41 da vtable, 0xA05DA0 nas janelas em geral): ela só chama o OnDraw se a janela estiver
// "suja" (+0x58 == 1). Enquanto a Pokédex estiver aberta, marca como suja para o pet animar e a arena aparecer ao chegar
extern "C" __declspec( dllexport ) void __fastcall PdxFrame( uptr self, void*, int arg ){
	if( I( self + 0x28 ) != 0 ) Set( self + 0x58, 1 );
	( (FnVoid1)0xA05DA0 )( self, arg );
}

// OnLBtnDown da UIPetInfoWnd (entrada 25 da vtable): nossos botões; o resto vai para a rotina original
extern "C" __declspec( dllexport ) void __fastcall PdxLBtn( uptr self, void*, int x, int y ){
	PdxClick( self, x, y );
	// faixa de cima (acima do visor): arrastar a janela, como a barra de título do cliente
	if( y < 86 && !( x >= 23 && x < 71 && y >= 16 && y < 64 ) ) y = 4;
	FN_PET_BASE_LBTN( self, x, y );
}

// ======================================================================== Personagem (Alt+Q)
// Porta de charwnd.cpp (Install/DrawLayout/AfterLayoutStub), ui.cpp (PaintCharacterWindow, CharGeo, CharacterSlotAt,
// CharacterTipPos, CharacterChildRects), game.cpp (ReadNativeEquip, ReadEquipStats, Substitute/LayoutChildren,
// StyleEquipChildren, InstallEquipLayout). Incluído por skillwnd.cpp (mesmo bloco).

#define VT_EQUIPWND 0x101232Cu
#define FN_EQUIP_SLOT ((FnEquipSlot)0x89B140)     // thiscall( janela, buf, encaixe ): preenche o ITEM_INFO do encaixe
#define FN_STRING_DTOR ((FnVoid)0x4E2EF0)
#define FN_STRING_ASSIGN ((FnStrAssign)0x4E3F40)
#define FN_CONN_INSTANCE ((FnConn)0xBFC810)
#define FN_SEND_PACKET ((FnSendPkt)0xBFC400)
#define FN_ITEM_NAME ((FnItemName)0x894AD0)       // ( x, y, largura, ITEM_INFO*, 0, 0, altura ): nome do item (refino, cor do tipo)
#define IAT_ISBADREADPTR 0xFA13E4u                // kernel32!IsBadReadPtr
#define AT_CHARACTER 0x8AFBC3u
#define AT_TABS_2_3 0x8AFA26u
#define EQ_TIP_RET 0x8B6499u
typedef void* ( __thiscall *FnEquipSlot )( uptr w, void* buf, int slot );
typedef void ( __thiscall *FnStrAssign )( uptr str, const char* s, unsigned n );
typedef void* ( __cdecl *FnConn )();
typedef int ( __thiscall *FnSendPkt )( void* conn, int len, void* buf );
typedef int ( __thiscall *FnItemName )( uptr w, int x, int y, int width, uptr info, int a, int b, int height );
typedef int ( __stdcall *FnBadRead )( const void* p, unsigned n );

#define S_BASE_EXP 0x15D4730u
#define S_BASE_NEXT 0x15D4738u
#define S_JOB_EXP 0x15D4740u
#define S_JOB_NEXT 0x15D4748u
#define S_BASE_LEVEL 0x15D4750u
#define S_STATUS_POINT 0x15D4754u
#define S_BONUS 0x15D476Cu
#define S_BASE 0x15D4784u
#define S_COST 0x15D479Cu
#define S_AMOTION 0x15D47B4u
#define S_ATK 0x15D47B8u
#define S_MDEF 0x15D47BCu
#define S_ATK2 0x15D47C0u
#define S_DEF 0x15D47C4u
#define S_DEF2 0x15D47C8u
#define S_MATK2 0x15D47D0u
#define S_MATK 0x15D47D4u
#define S_MDEF2 0x15D47D8u
#define S_HIT 0x15D47DCu
#define S_FLEE 0x15D47E0u
#define S_CRIT 0x15D47E4u
#define S_FLEE2 0x15D47E8u
#define G_CART 0x15D8D1Cu

enum { CHAR_W = 416, CHAR_H = 514, CHAR_OTHER_H = 284, CHAR_TAB_W = 280, CHAR_TAB_H = 196 };
enum { CH_STAT0 = 10, CH_MOUNT = 30, CH_VISUAL = 31, CH_TITLES = 32, CH_DAMAGE = 33 };
#define N_JOB RGBC( 132, 181, 115 )
#define N_EDGE RGBC( 206, 206, 198 )

static const char CHECK_OFF[] = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA\\codex\\caixa.bmp";
static const char CHECK_ON[] = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA\\codex\\caixa_on.bmp";

// opção do personagem no cliente (sessão): falcão 0x10, montaria 0x20, carrinho 0x08...  (achada comparando a memória com @option)
#define S_OPTION 0x15D4014u
#define IAT_GETTICKCOUNT 0xFA120Cu
typedef u32 ( __stdcall *FnTick )();
static const char UI_DIR[] = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA\\";

static int Ok( uptr a, unsigned n ){ return a >= 0x10000u && !( (FnBadRead)P( IAT_ISBADREADPTR ) )( (const void*)a, n ); }
static int CK( int v ){ return ( v * 86 + 50 ) / 100; } // referência 484x597 reduzida por 0.86

// ---------------------------------------------------------------- geometria (CharGeo)
struct Geo { int margin, box, row, top, label, ry, rh, closeX, closeY, closeS, visW, visX, cartW, cartX, checkW, shift; };
static void MakeGeo( Geo* g, int other ){
	g->margin = CK( 27 ); g->box = CK( 38 ); g->row = CK( 44 ); g->top = CK( 138 ); g->label = CK( 140 );
	g->ry = CK( 97 ); g->rh = CK( 28 );
	g->closeX = CHAR_W - CK( 43 ); g->closeY = CK( 11 ); g->closeS = CK( 22 );
	g->visW = CK( 108 ); g->visX = CHAR_W - CK( 27 ) - CK( 108 );
	g->cartW = CK( 92 ); g->cartX = CHAR_W - CK( 27 ) - CK( 108 ) - CK( 8 ) - CK( 92 );
	g->checkW = CK( 130 );
	g->shift = 0;
	if( other ){ g->shift = -CK( 38 ); g->ry += g->shift; g->top += g->shift; }
}
static int SlotX( const Geo* g, int right ){ return right ? CHAR_W - g->margin - g->box : g->margin; }
static int SlotY( const Geo* g, int r ){ return g->top + r * g->row; }

static const int LEFT_IDX[6] = { 8, 0, 1, 2, 3, 15 };
static const int RIGHT_IDX[5] = { 9, 4, 5, 6, 7 };
static const char* LEFT_LBL[6] = { "Topo", "Baixo", "M\xE3o Direita", "Capa", "Acess\xF3rio 1", "Muni\xE7\xE3o" };
static const char* RIGHT_LBL[5] = { "Meio", "Armadura", "M\xE3o Esquerda", "Sapatos", "Acess\xF3rio 2" };

// ---------------------------------------------------------------- strings do cliente (std::string MSVC)
static int Has( const char* s, const char* sub ){
	for( ; *s; s++ ){
		int k = 0;
		while( sub[k] && s[k] == sub[k] ) k++;
		if( !sub[k] ) return 1;
	}
	return 0;
}

// texto de uma std::string do cliente em str (tamanho +0x10, capacidade +0x14); 0 se não for válida
static const char* StdStr( uptr str ){
	if( !Ok( str, 0x18 ) ) return 0;
	u32 size = (u32)I( str + 0x10 ), cap = (u32)I( str + 0x14 );
	if( size > 260 || cap < 15 ) return 0;
	uptr data = cap >= 16 ? P( str ) : str;
	if( !Ok( data, size + 1 ) ) return 0;
	return (const char*)data;
}

static int StrEq( const char* a, const char* b ){
	while( *a && *a == *b ){ a++; b++; }
	return *a == *b;
}

static void AssignStr( uptr str, const char* s ){
	const char* cur = StdStr( str );
	if( cur && StrEq( cur, s ) ) return;
	FN_STRING_ASSIGN( str, s, (unsigned)StrLen( s ) );
}

// ---------------------------------------------------------------- filhos da janela: ficam / saem
struct Keep { uptr vt; const char* image; int x, y, w, h; uptr only; }; // only != 0: só aquele filho
enum { KEEP_NATIVE = -0x7FFF };

static void DetachNode( uptr parent, uptr node, uptr child ){
	uptr next = P( node ), prev = P( node + 4 );
	if( !Ok( prev, 4 ) || !Ok( next + 4, 4 ) ) return;
	Set( prev, (int)next );
	Set( next + 4, (int)prev );
	u32 n = (u32)I( parent + 0x50 + 4 );
	if( n > 0 ) Set( parent + 0x50 + 4, (int)( n - 1 ) );
	Set( child + 0x1C, -10000 ); // se algo ainda testar o retângulo
}

static int g_layoutHide; // 1: filhos que saem ficam escondidos na lista (a janela os libera ao fechar) em vez de soltos dela (vazam)
static void LayoutChildren( uptr w, const Keep* keep, int nKeep ){
	uptr head = P( w + 0x50 );
	if( !Ok( head, 8 ) ) return;
	uptr node = P( head );
	for( int i = 0; i < 128 && node && node != head; i++ ){
		if( !Ok( node, 12 ) ) break;
		uptr next = P( node ), child = P( node + 8 );
		if( !Ok( child, 0xC0 ) ) break;
		uptr cvt = P( child );
		const char* img = ( cvt == 0x1009FF0u || cvt == 0x100C818u || cvt == 0x100AFE4u || cvt == 0x100A278u || cvt == 0x100DE34u ) ? 0 : StdStr( child + 0xBC );
		const Keep* k = 0;
		for( int j = 0; j < nKeep && !k; j++ ){
			const Keep& c = keep[j];
			if( ( c.only == 0 || c.only == child ) && ( c.vt == 0 || c.vt == cvt ) && ( c.image == 0 || ( img && Has( img, c.image ) ) ) ) k = &c;
		}
		if( k && k->x == KEEP_NATIVE ){
			// fica onde o cliente o pôs
		}else if( k ){
			if( k->w > 0 && k->h > 0 && ( I( child + 0x14 ) != k->w || I( child + 0x18 ) != k->h ) ) ResizeSurface( child, k->w, k->h );
			Set( child + 0x1C, k->x );
			Set( child + 0x20, k->y );
		}else if( g_layoutHide ){
			Set( child + 0x28, 0 );
			Set( child + 0x1C, -10000 );
		}else{
			DetachNode( w, node, child );
		}
		node = next;
	}
}

// fechar e "Exibir Equip." com as imagens do tema; o carrinho só aparece com carrinho
static void StyleEquipChildren( uptr w ){
	uptr head = P( w + 0x50 );
	if( !Ok( head, 8 ) ) return;
	uptr node = P( head );
	int cart = Ok( G_CART, 4 ) ? I( G_CART ) : 0;
	for( int i = 0; i < 64 && node && node != head; i++ ){
		if( !Ok( node, 12 ) ) break;
		uptr c = P( node + 8 );
		if( c && Ok( c, 0xF0 ) ){
			uptr vt = P( c );
			const char* img = ( vt == 0x1009FF0u || vt == 0x100C818u || vt == 0x100AFE4u || vt == 0x100A278u || vt == 0x100DE34u ) ? 0 : StdStr( c + 0xBC );
			if( img && ( Has( img, "sys_close" ) || Has( img, "codex\\fechar" ) ) ){
				if( !Has( img, "fechar" ) ){
					char a[200], b[200];
					Cat( Cat( a, CODEX_DIR ), "fechar.bmp" );
					Cat( Cat( b, CODEX_DIR ), "fechar_on.bmp" );
					FN_SET_IMAGE( c, a, 0, 0 ); FN_SET_IMAGE( c, b, 1, 0 ); FN_SET_IMAGE( c, b, 2, 0 );
				}
			}else if( img && Has( img, "btn_items" ) && cart <= 0 ){
				Set( c + 0x1C, -10000 ); // botão Carrinho: só com carrinho
			}else if( vt == 0x1009FF0u ){
				AssignStr( c + 0x98, CHECK_OFF );
				AssignStr( c + 0x80, CHECK_ON );
				Set( c + 0xE4, (int)RGBC( 41, 41, 41 ) );
				Set( c + 0xE8, 12 );
			}
		}
		node = P( node );
	}
}

static void EquipSubstitute( uptr w, int other, int tab ){
	Geo g; MakeGeo( &g, 0 );
	int cw = tab >= 2 ? CHAR_TAB_W : CHAR_W, ch = tab >= 2 ? CHAR_TAB_H : ( other ? CHAR_OTHER_H : CHAR_H );
	if( I( w + 0x14 ) != cw || I( w + 0x18 ) != ch ){ if( !ResizeSurface( w, cw, ch ) ) return; }
	Keep keep[9];
	for( int i = 0; i < 9; i++ ) keep[i].only = 0;
	int cx, cy, cwid = g.closeS;
	if( tab >= 2 ){ cx = CHAR_TAB_W - 35; }
	else cx = g.closeX;
	cy = g.closeY;
	keep[0].vt = 0; keep[0].image = "sys_close"; keep[0].x = cx; keep[0].y = cy; keep[0].w = cwid; keep[0].h = cwid;
	keep[1].vt = 0; keep[1].image = "codex\\fechar"; keep[1].x = cx; keep[1].y = cy; keep[1].w = cwid; keep[1].h = cwid;
	keep[2].vt = 0x1009FF0; keep[2].image = 0;
	keep[3].vt = 0; keep[3].image = "btn_items";
	if( tab >= 2 ){
		keep[2].x = -10000; keep[2].y = -10000; keep[2].w = g.checkW; keep[2].h = 14;
		keep[3].x = -10000; keep[3].y = -10000; keep[3].w = g.cartW; keep[3].h = g.rh;
	}else{
		keep[2].x = g.margin; keep[2].y = g.ry + ( g.rh - 14 ) / 2; keep[2].w = g.checkW; keep[2].h = 14;
		keep[3].x = g.cartX; keep[3].y = g.ry; keep[3].w = g.cartW; keep[3].h = g.rh;
	}
	keep[4].vt = 0x100C818; keep[4].image = 0; keep[4].x = KEEP_NATIVE;
	keep[5].vt = 0x100AFE4; keep[5].image = 0; keep[5].x = KEEP_NATIVE;
	keep[6].vt = 0x100A278; keep[6].image = 0; keep[6].x = KEEP_NATIVE;
	keep[7].vt = 0; keep[7].image = "btn_apply"; keep[7].x = KEEP_NATIVE;
	keep[8].vt = 0; keep[8].image = "\\btn_close"; keep[8].x = KEEP_NATIVE;
	LayoutChildren( w, keep, 9 );
	StyleEquipChildren( w );
}

// ---------------------------------------------------------------- pacotes e ações
static void SendPkt( const u8* data, int len ){
	u8 buf[96];
	if( len > 96 ) return;
	for( int i = 0; i < len; i++ ) buf[i] = data[i];
	void* conn = FN_CONN_INSTANCE();
	if( conn ) FN_SEND_PACKET( conn, len, buf );
}

static void SetTab( uptr w, int tab ){
	uptr vt = P( w );
	( (FnSendMsg)P( vt + 37 * 4 ) )( w, 0, 0x16, tab, 0, 0, 0 );
}

// ---------------------------------------------------------------- desenho
struct Hit { int x, y, w, h, action; };
struct EqHits { uptr w; int n; Hit h[12]; };
static EqHits g_eqHits[2];
extern "C" __declspec( dllexport ) volatile int g_feetY = 0x95; // pés do personagem (lido pelo OnDraw do cliente)

static char* CatU( char* d, u32 v ){
	char t[12]; int n = 0;
	do{ t[n++] = (char)( '0' + v % 10 ); v /= 10; }while( v );
	while( n ) *d++ = t[--n];
	*d = 0;
	return d;
}

// "xx,y%" (uma casa decimal, vírgula)
static char* CatPct( char* d, double r ){
	int p = (int)( r * 1000.0 + 0.5 );
	d = CatInt( d, p / 10 );
	*d++ = ','; *d++ = (char)( '0' + p % 10 ); *d++ = '%'; *d = 0;
	return d;
}

static void ExpBar( uptr self, int bx, int by, int bw, u32 cur, u32 next, u32 color, const char* left ){
	double r = next ? (double)cur / (double)next : 0.0;
	if( r > 1.0 ) r = 1.0;
	Fill( self, bx, by, bw, 4, N_TRACK );
	if( r > 0 ){ int fw = (int)( bw * r ); if( fw < 2 ) fw = 2; Fill( self, bx, by, fw, 4, color ); }
	Text( self, bx, by + 7, left, FONT_H, N_SOFT, 0, LEFT, 0 );
	char v[64], pct[16];
	CatPct( pct, r );
	if( next == 0 ){ Cat( v, "M\xE1x." ); }
	else{
		char* e = CatU( v, cur ); *e++ = '/'; e = CatU( e, next ); *e++ = ' '; *e++ = '('; e = Cat( e, pct ); *e++ = ')'; *e = 0;
		if( TextW( self, v, StrLen( v ), FONT_H, 0 ) > bw - TextW( self, left, StrLen( left ), FONT_H, 0 ) - 10 ) Cat( v, pct );
	}
	Text( self, bx + bw, by + 7, v, FONT_H, N_SOFT, 0, RIGHT, 0 );
}

static void AddHit( EqHits* h, int x, int y, int w, int ht, int action ){
	if( h->n < 12 ){ Hit* t = &h->h[h->n++]; t->x = x; t->y = y; t->w = w; t->h = ht; t->action = action; }
}

static void PaintEquip( uptr self, int other, int tab ){
	Geo g; MakeGeo( &g, other );
	EqHits* nw = &g_eqHits[other ? 1 : 0];
	nw->w = self; nw->n = 0;
	g_feetY = 274 + g.shift;
	const int W = CHAR_W, M = g.margin, BOX = g.box;
	const int costume = tab == 1;
	Img( self, 0, 0, other ? "equipamento_bg.bmp" : tab >= 2 ? "personagem_abas_bg.bmp" : "personagem_bg.bmp" );
	Text( self, M, CK( 16 ), other ? "Equipamento" : "Personagem", TITLE_H, N_INK, 1, LEFT, 0 );

	int job = I( S_JOB );
	if( !other && tab < 2 ){
		const int BW = CK( 206 ), BY = CK( 58 );
		char l1[40], l2[64];
		CatInt( Cat( l1, "Base Nv. " ), I( S_BASE_LEVEL ) );
		{ char* e = Cat( l2, JobName( job ) ); e = Cat( e, " Nv. " ); CatInt( e, I( S_JOB_LEVEL ) ); }
		ExpBar( self, M, BY, BW, (u32)I( S_BASE_EXP ), (u32)I( S_BASE_NEXT ), N_BASE, l1 );
		ExpBar( self, W - M - BW, BY, BW, (u32)I( S_JOB_EXP ), (u32)I( S_JOB_NEXT ), N_JOB, l2 );
	}

	// Títulos e Dano (abas 2 e 3 da nativa): ao lado do X
	if( !other ){
		const int tabs = tab >= 2;
		const int BH = CK( 24 ), BYY = g.closeY + ( g.closeS - BH ) / 2;
		const int closeX = tabs ? CHAR_TAB_W - 35 : g.closeX;
		const int DW = CK( 52 ), TW = CK( 64 ), DX = closeX - 8 - DW, TX = DX - 6 - TW;
		Img( self, TX, BYY, tab == 2 ? "titulos_on.bmp" : "titulos.bmp" );
		Img( self, DX, BYY, tab == 3 ? "dano_on.bmp" : "dano.bmp" );
		AddHit( nw, TX, BYY, TW, BH, CH_TITLES );
		AddHit( nw, DX, BYY, DW, BH, CH_DAMAGE );
		if( tabs ){ Set( self + 0xD4, 0x14 ); return; } // o resto é do conteúdo do cliente
	}

	// Mostrar Visual (troca a aba da nativa)
	Img( self, g.visX, g.ry, costume ? "visual_on.bmp" : "visual.bmp" );
	AddHit( nw, g.visX, g.ry, g.visW, g.rh, CH_VISUAL );

	// encaixes
	for( int side = 0; side < 2; side++ ){
		int right = side == 1, rows = right ? 5 : 6;
		for( int r = 0; r < rows; r++ ){
			int idx = right ? RIGHT_IDX[r] : LEFT_IDX[r];
			if( ( costume || other ) && idx == 15 ) continue;
			int sx = SlotX( &g, right ), sy = SlotY( &g, r );
			Img( self, sx, sy, "slot.bmp" );
			__declspec( align( 8 ) ) u8 buf[0x200];
			for( int q = 0; q < 0x200; q++ ) buf[q] = 0;
			FN_EQUIP_SLOT( self, buf, idx );
			// id do item (std::string em +0x2C: tamanho +0x3C, capacidade +0x40)
			int has = 0;
			u32 size = (u32)I( (uptr)buf + 0x3C ), cap = (u32)I( (uptr)buf + 0x40 );
			if( size > 0 && size <= 12 ){
				const char* t = cap >= 16 ? (const char*)P( (uptr)buf + 0x2C ) : (const char*)( (uptr)buf + 0x2C );
				has = Ok( (uptr)t, size ) && t[0] >= '0' && t[0] <= '9';
			}
			int ty = sy + ( BOX - FONT_H ) / 2 - 1;
			if( has ){
				FN_ITEM_ICON( self, sx + ( BOX - 32 ) / 2, sy + ( BOX - 32 ) / 2, (uptr)buf, 0, 0 );
				if( right ) FN_ITEM_NAME( self, sx - 7 - g.label, ty, g.label, (uptr)buf, 0, 0, FONT_H );
				else FN_ITEM_NAME( self, sx + BOX + 7, ty, g.label, (uptr)buf, 0, 0, FONT_H );
			}else{
				const char* lbl = right ? RIGHT_LBL[r] : LEFT_LBL[r];
				if( right ) Text( self, sx - 7, ty, lbl, FONT_H, N_EMPTY, 0, RIGHT, g.label );
				else Text( self, sx + BOX + 7, ty, lbl, FONT_H, N_EMPTY, 0, LEFT, g.label );
			}
			FN_STRING_DTOR( (uptr)buf + 0x2C );
			FN_STRING_DTOR( (uptr)buf + 0x44 );
		}
	}

	// falcão, montaria ou carrinho (só quando tem): duplo clique tira
	{
		u32 opt = Ok( S_OPTION, 4 ) ? (u32)I( S_OPTION ) : 0;
		int mount = ( opt & 0x30 ) != 0, cartOn = Ok( G_CART, 4 ) && I( G_CART ) > 0;
		if( !costume && !other && ( mount || cartOn ) ){
			int falcon = ( opt & 0x10 ) != 0;
			int sx = SlotX( &g, 1 ), sy = SlotY( &g, 5 );
			Img( self, sx, sy, "slot.bmp" );
			const char* label;
			char path[220];
			if( mount ){
				Cat( Cat( path, "effect\\" ), falcon ? "\xC6\xC8\xC4\xDC.tga" : "\xB6\xF3\xC0\xCC\xB5\xF9.tga" );
				BitmapRes( self, sx + ( BOX - 32 ) / 2, sy + ( BOX - 32 ) / 2, GetRes( path ) );
				label = falcon ? "Falc\xE3o" : "Montaria";
			}else{
				Cat( Cat( path, UI_DIR ), "item\\mc_pushcart.bmp" );
				BitmapRes( self, sx + ( BOX - 24 ) / 2, sy + ( BOX - 24 ) / 2, GetRes( path ) );
				label = "Carrinho";
			}
			Text( self, sx - 7, sy + ( BOX - FONT_H ) / 2 - 1, label, FONT_H, N_INK, 0, RIGHT, 0 );
			AddHit( nw, sx, sy, BOX, BOX, CH_MOUNT );
		}
	}

	// atributos
	if( !other ){
		const int SY = CK( 409 ), RP = CK( 24 ), S0 = SY + CK( 14 ), PB = CK( 18 );
		int points = I( S_STATUS_POINT );
		Fill( self, M, SY, W - 2 * M, 1, N_EDGE );
		static const char* STAT[6] = { "For", "Agi", "Vit", "Int", "Des", "Sor" };
		for( int i = 0; i < 6; i++ ){
			int ry = S0 + i * RP, ty = ry + ( PB - FONT_H ) / 2 - 1;
			Text( self, M, ty, STAT[i], FONT_H, N_INK, 0, LEFT, 0 );
			char b[24]; char* e = CatInt( b, I( S_BASE + i * 4 ) ); e = Cat( e, " +" ); CatInt( e, I( S_BONUS + i * 4 ) );
			Text( self, CK( 64 ), ty, b, FONT_H, N_INK, 0, LEFT, 0 );
			int cost = I( S_COST + i * 4 ), can = cost > 0 && cost <= points;
			int bx = CK( 136 );
			Img( self, bx, ry, "mais.bmp" );
			Text( self, bx + PB / 2, ty, "+", FONT_H, can ? N_INK : N_EMPTY, 1, CENTER, 0 );
			if( can ) AddHit( nw, bx, ry, PB, PB, CH_STAT0 + i );
		}
		struct Row { const char* label; int a, b, two; };
		Row midc[4] = { { "Atq", I( S_ATK ), I( S_ATK2 ), 1 }, { "Atqm", I( S_MATK ), I( S_MATK2 ), 1 }, { "Precis\xE3o", I( S_HIT ), 0, 0 }, { "Cr\xEDtico", I( S_CRIT ), 0, 0 } };
		Row rgt[4] = { { "Def", I( S_DEF ), I( S_DEF2 ), 1 }, { "Defm", I( S_MDEF ), I( S_MDEF2 ), 1 }, { "Esquiva", I( S_FLEE ), I( S_FLEE2 ), 1 }, { "Vel. Atq", 200 - I( S_AMOTION ) / 10, 0, 0 } };
		for( int i = 0; i < 4; i++ ){
			int ty = S0 + i * RP + ( PB - FONT_H ) / 2 - 1;
			char b[32]; char* e;
			Text( self, CK( 175 ), ty, midc[i].label, FONT_H, N_INK, 0, LEFT, 0 );
			e = CatInt( b, midc[i].a ); if( midc[i].two ){ e = Cat( e, " + " ); CatInt( e, midc[i].b ); }
			Text( self, CK( 305 ), ty, b, FONT_H, N_INK, 0, RIGHT, 0 );
			Text( self, CK( 321 ), ty, rgt[i].label, FONT_H, N_INK, 0, LEFT, 0 );
			e = CatInt( b, rgt[i].a ); if( rgt[i].two ){ e = Cat( e, " + " ); CatInt( e, rgt[i].b ); }
			Text( self, W - M, ty, b, FONT_H, N_INK, 0, RIGHT, 0 );
		}
		if( points > 0 ){
			char b[64]; char* e = Cat( b, "Voc\xEA tem " ); e = CatInt( e, points );
			Cat( e, points == 1 ? " ponto de atributo" : " pontos de atributo" );
			Text( self, W - M, CHAR_H - CK( 34 ), b, FONT_H, N_GREEN, 0, RIGHT, 0 );
		}
	}
}

// ---------------------------------------------------------------- cliques nas ações nossas
static void EquipClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down );
	s_down = down;
	if( !edge ) return;
	EqHits* nw = &g_eqHits[I( self + 0x94 ) != 0 ? 1 : 0];
	if( nw->w != self ) return;
	for( int k = 0; k < nw->n; k++ ){
		const Hit* h = &nw->h[k];
		if( x < h->x || x >= h->x + h->w || y < h->y || y >= h->y + h->h ) continue;
		int a = h->action, tab = I( self + 0xD0 );
		if( a >= CH_STAT0 && a < CH_STAT0 + 6 ){ u8 p[5] = { 0xBB, 0x00, (u8)( 13 + a - CH_STAT0 ), 0x00, 1 }; SendPkt( p, 5 ); } // CZ_STATUS_CHANGE
		else if( a == CH_TITLES || a == CH_DAMAGE ){ int want = a == CH_TITLES ? 2 : 3; SetTab( self, tab == want ? 0 : want ); }
		else if( a == CH_VISUAL ) SetTab( self, tab == 1 ? 0 : 1 );
		else if( a == CH_MOUNT ){ // duplo clique tira falcão/montaria/carrinho (CZ_UNINSTALLATION)
			static u32 s_last;
			u32 now = ( (FnTick)P( IAT_GETTICKCOUNT ) )();
			if( s_last && now - s_last < 450 ){ u8 p[3] = { 0x35, 0x0B, 0 }; SendPkt( p, 3 ); s_last = 0; }
			else s_last = now;
		}
		return;
	}
}

// ---------------------------------------------------------------- pontos de entrada
// substitui a chamada de DrawBitmap (fundo) no início do OnDraw da UIEquipWnd: o fundo vira o layout inteiro
extern "C" __declspec( dllexport ) void __fastcall EquipDraw( uptr self, void*, int, int, void*, int ){
	int other = I( self + 0x94 ) != 0, tab = I( self + 0xD0 );
	EquipSubstitute( self, other, tab );
	PaintEquip( self, other, tab );
}

// depois do nosso fundo: Equip/Visual -> o personagem; Título/Dano -> o conteúdo dessas abas (esi = janela)
extern "C" __declspec( dllexport ) __declspec( naked ) void EquipAfterStub(){
	__asm{
		cmp dword ptr [esi + 0xD0], 2
		jl character
		push AT_TABS_2_3
		ret
	character:
		push AT_CHARACTER
		ret
	}
}

// qual encaixe está em (x, y): só o ícone (clique, arrastar, soltar) ou ícone + nome (dica)
static int SlotIdxAt( int x, int y, int wide, int costume, int other ){
	Geo g; MakeGeo( &g, other );
	for( int side = 0; side < 2; side++ ){
		int right = side == 1, sx = SlotX( &g, right );
		int x0 = ( right && wide ) ? sx - 7 - g.label : sx, x1 = ( !right && wide ) ? sx + g.box + 7 + g.label : sx + g.box;
		if( x < x0 || x >= x1 ) continue;
		int rows = right ? 5 : 6;
		for( int r = 0; r < rows; r++ ){
			int sy = SlotY( &g, r );
			if( y < sy || y >= sy + g.box ) continue;
			int idx = right ? RIGHT_IDX[r] : LEFT_IDX[r];
			if( idx == 15 && ( costume || other ) ) return -1;
			return idx;
		}
	}
	return -1;
}

static uptr SlotAt( uptr self, uptr buf, int x, int y, int wide ){
	int tab = I( self + 0xD0 ), other = I( self + 0x94 ) != 0;
	EquipClick( self, x, y );
	int slot = SlotIdxAt( x, y, wide, tab == 1, other );
	FN_EQUIP_SLOT( self, (void*)buf, slot );
	return buf;
}
extern "C" __declspec( dllexport ) uptr __fastcall SlotAtIcon( uptr self, void*, uptr buf, int x, int y ){ return SlotAt( self, buf, x, y, 0 ); }
extern "C" __declspec( dllexport ) uptr __fastcall SlotAtWide( uptr self, void*, uptr buf, int x, int y ){ return SlotAt( self, buf, x, y, 1 ); }

// posição da dica do nome do item: logo abaixo do nome do encaixe sob o mouse
static void __cdecl EquipTipPos( int mx, int my, int* x, int* y, uptr self ){
	int other = I( self + 0x94 ) != 0;
	Geo g; MakeGeo( &g, other );
	int right = mx >= CHAR_W / 2;
	*x = right ? SlotX( &g, 1 ) - 7 - g.label : SlotX( &g, 0 ) + g.box + 4;
	int r = ( my - g.top ) / g.row;
	if( my < g.top ) r = 0;
	if( r < 0 ) r = 0;
	if( r > 5 ) r = 5;
	*y = SlotY( &g, r ) + g.box - 4;
}

// dica do nome do item (0x8B63D0): x/y em [ebp-240h]/[ebp-244h], mouse em ebx / [ebp-248h]; continua em 0x8B6499 (janela em edi)
extern "C" __declspec( dllexport ) __declspec( naked ) void EquipTipStub(){
	__asm{
		push edi
		lea eax, [ebp - 0x244]
		push eax
		lea eax, [ebp - 0x240]
		push eax
		push dword ptr [ebp - 0x248]
		push ebx
		call EquipTipPos
		add esp, 20
		mov eax, EQ_TIP_RET
		jmp eax
	}
}

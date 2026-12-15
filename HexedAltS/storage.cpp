// ======================================================================== armazém, carrinho (Alt+W), pesquisa e filtro
// Porta de charwnd.cpp (InstallStorage/InstallCartAndSearch, MapPoint, stubs de dica), ui.cpp (PaintStorageWindow,
// PaintCartWindow, PaintSearchWindow) e game.cpp (SubstituteStorageWindow, FixListWindow, ReadItemList, ReadStorageView).
// Incluído por skillwnd.cpp depois de equip.cpp (usa Ok, StdStr, ...).

enum { ST_W = 340, ST_H = 456, ST_M = 16, ST_ROWS = 8, ST_TOP = 98, ST_RH = 36, ST_ROW_W = 300, ST_ROW_H = 32 };
enum { ST_TAB_Y = 40, ST_TAB_W = 72, ST_TAB_H = 22, ST_TAB_GAP = 6, ST_FILTER_Y = ST_TOP + ST_ROWS * ST_RH + 4 };
enum { CART_W = 326, CART_GRID_Y = 46, CART_H = CART_GRID_Y + 7 * 36 + 30 };
enum { SR_W = 332, SR_M = 16, SR_ROWS = 6, SR_TOP = 46, SR_RH = 36, SR_ROW_W = 300, SR_ROW_H = 32, SR_H = SR_TOP + SR_ROWS * SR_RH + 10 };
#define VT_STORAGE 0x101C9C0u
#define VT_CART 0x101D4B8u
#define VT_SEARCH 0x101C8E8u
#define VT_FILTER 0x101C810u
#define ST_TIP_RET 0x9483B3u
#define CA_TIP_RET 0x9490A3u
#define SR_TIP_RET 0x947FB3u
#define FI_TIP_RET 0x9481B3u
#define G_CART_COUNT 0x15D4034u // itens, máximo, peso, peso máximo do carrinho (4 ints)

static const char* g_stTabs[8] = { "Itens", "Cash", "Armadura", "Visual", "Armas", "Muni\xE7\xE3o", "Cartas", "Etc" };

static void Invalidate( uptr w ){
	uptr vt = P( w );
	( (FnVoid)P( vt + 38 * 4 ) )( w );
}

// itens da lista nativa da janela (std::list em +0xC8), na ordem da grade; devolve quantos entraram em out
static int GatherItems( uptr w, int maxItems, uptr* out, int* pScroll, int* pTotal ){
	int scroll = I( w + 0xB8 ), cols = I( w + 0xC0 );
	if( scroll < 0 ) scroll = 0;
	if( cols < 1 ) cols = 1;
	uptr head = P( w + 0xC8 );
	uptr node = Ok( head, 4 ) ? P( head ) : 0;
	int n = 0, total = 0;
	for( int k = 0; node && node != head && k < 2000 && Ok( node, 12 ); k++ ){
		if( total >= scroll * cols && n < maxItems ) out[n++] = node + 8;
		total++;
		node = P( node );
	}
	*pScroll = scroll; *pTotal = total;
	return n;
}

static void ScrollBar( uptr self, int x, int top, int h, int visible, int total, int scroll ){
	if( total <= visible ) return;
	int th = h * visible / total; if( th < 20 ) th = 20;
	int den = total - visible; if( den < 1 ) den = 1;
	Fill( self, x, top, 3, h, N_TRACK );
	Fill( self, x, top + ( h - th ) * scroll / den, 3, th, N_BASE );
}

// ---------------------------------------------------------------- janelas de lista da família do inventário (FixListWindow)
static void ListWindowFix( uptr w, int width, int height, int rows, int cols, const int* offs, int nOffs, int closeOfs ){
	int changed = 0;
	if( I( w + 0x14 ) != width || I( w + 0x18 ) != height ){ if( !ResizeSurface( w, width, height ) ) return; changed = 1; }
	if( I( w + 0xBC ) != rows || I( w + 0xC0 ) != cols ){ Set( w + 0xBC, rows ); Set( w + 0xC0, cols ); changed = 1; }
	if( changed ) FN_INV_SCROLL( w );
	for( int k = 0; k < nOffs; k++ ){
		uptr c = P( w + offs[k] );
		if( Ok( c, 0x24 ) && I( c + 0x1C ) != -10000 ) Place( c, -10000, -10000 );
	}
	// título (texto estático do cliente, sem campo na janela): fora
	uptr head = P( w + 0x50 );
	if( Ok( head, 8 ) ){
		uptr node = P( head );
		for( int i = 0; i < 64 && node && node != head && Ok( node, 12 ); i++ ){
			uptr child = P( node + 8 );
			if( Ok( child, 0x24 ) && P( child ) == 0x1009160u && I( child + 0x20 ) == 2 ) Place( child, -10000, -10000 );
			node = P( node );
		}
	}
	if( closeOfs ){
		uptr c = P( w + closeOfs );
		if( Ok( c, 0x24 ) ){
			if( I( c + 0x14 ) != 19 ) Restyle( c, "fechar.bmp", "fechar_on.bmp", 19, 19 );
			if( I( c + 0x1C ) != width - 35 ) Place( c, width - 35, 10 );
		}
	}
}

// ---------------------------------------------------------------- armazém
static int StTabX( int k ){ return ST_M + ( k % 4 ) * ( ST_TAB_W + ST_TAB_GAP ); }
static int StTabY( int k ){ return ST_TAB_Y + ( k / 4 ) * ( ST_TAB_H + 4 ); }

static void StPlace( uptr c, int x, int y, int* moved ){
	if( Ok( c, 0x24 ) && ( I( c + 0x1C ) != x || I( c + 0x20 ) != y ) ){
		Place( c, x, y );
		if( x > -1000 ){ Invalidate( c ); *moved = 1; } // o filho é composto na superfície da janela
	}
}

static void StorageLayout( uptr w ){
	int changed = 0, moved = 0;
	if( I( w + 0x14 ) != ST_W || I( w + 0x18 ) != ST_H ){ if( !ResizeSurface( w, ST_W, ST_H ) ) return; changed = 1; }
	if( I( w + 0xBC ) != ST_ROWS ){ Set( w + 0xBC, ST_ROWS ); Set( w + 0xC0, 1 ); changed = 1; }
	if( changed ) FN_INV_SCROLL( w );
	static const int OFF[5] = { 0x13C, 0x148, 0xA0, 0x9C, 0xA4 }; // título, abas, rolagem, redimensionar, "fechar"
	for( int k = 0; k < 5; k++ ) StPlace( P( w + OFF[k] ), -10000, -10000, &moved );
	for( int k = 0; k < 8; k++ ) StPlace( P( w + 0xE0 + k * 4 ), ST_M + k * 26, ST_FILTER_Y, &moved );
	uptr c = P( w + 0xD4 );
	if( Ok( c, 0x24 ) ){ // ordem (combobox): aberta, cresce para cima com a lista; o canto de baixo fica no lugar do tema
		int chh = I( c + 0x18 ); if( chh < 18 ) chh = 18;
		StPlace( c, ST_W - ST_M - 62, ST_FILTER_Y + 3 - ( chh - 18 ), &moved );
	}
	StPlace( P( w + 0xA8 ), ST_W - ST_M - 23, ST_H - 32, &moved );
	StPlace( P( w + 0xD0 ), ST_W - ST_M - 23 - 4 - 121, ST_H - 32, &moved );
	// o X do sistema não tem campo na janela: é o botão filho (classe 0x1009910) que sobra
	uptr a4 = P( w + 0xA4 ), a8 = P( w + 0xA8 ), head = P( w + 0x50 );
	if( Ok( head, 8 ) ){
		uptr node = P( head );
		for( int i = 0; i < 64 && node && node != head && Ok( node, 12 ); i++ ){
			uptr child = P( node + 8 );
			if( Ok( child, 0x24 ) && child != a4 && child != a8 && P( child ) == 0x1009910u ){
				if( I( child + 0x14 ) != 19 ) Restyle( child, "fechar.bmp", "fechar_on.bmp", 19, 19 );
				StPlace( child, ST_W - 35, 10, &moved );
			}
			node = P( node );
		}
	}
	if( moved ) Invalidate( w ); // sem isso fica a imagem velha do filho no lugar antigo
}

static void PaintStorage( uptr self ){
	const int W = ST_W, M = ST_M;
	int tab = I( self + 0x160 ), total = I( self + 0xCC );
	uptr items[ST_ROWS];
	int scroll, dummy;
	int n = GatherItems( self, ST_ROWS, items, &scroll, &dummy );
	Img( self, 0, 0, "armazem_bg.bmp" );
	Text( self, M, 14, "Armaz\xE9m", TITLE_H, N_INK, 1, LEFT, 0 );
	for( int k = 0; k < 8; k++ ){
		int tx = StTabX( k ), ty = StTabY( k ), on = tab == k;
		Img( self, tx, ty, on ? "st_aba_on.bmp" : "st_aba.bmp" );
		Text( self, tx + ST_TAB_W / 2, ty + ( ST_TAB_H - FONT_H ) / 2 - 1, g_stTabs[k], FONT_H, N_INK, on, CENTER, ST_TAB_W - 6 );
	}
	for( int i = 0; i < ST_ROWS; i++ ){
		int y = ST_TOP + i * ST_RH;
		Img( self, M, y, "st_linha.bmp" );
		if( i >= n ) continue;
		FN_ITEM_ICON( self, M + 4, y + 4, items[i], 0, 0 );
		FN_ITEM_NAME( self, M + 40, y + 10, ST_ROW_W - 48, items[i], 0, 0, FONT_H );
	}
	if( n == 0 ) Text( self, M + ST_ROW_W / 2, ST_TOP + 10, "Nenhum item nesta aba", FONT_H, N_EMPTY, 0, CENTER, 0 );
	ScrollBar( self, W - M - 4, ST_TOP, ST_ROWS * ST_RH - 4, ST_ROWS, total, scroll );
	// rodapé: ocupação ("12/300" do cliente vira "12 / 300")
	const char* cnt = StdStr( self + 0x124 );
	char b[48]; char* e = Cat( b, "Itens " );
	if( cnt ){
		for( int k = 0; cnt[k] && e < b + 40; k++ ){
			if( cnt[k] == '/' ){ *e++ = ' '; *e++ = '/'; *e++ = ' '; } else *e++ = cnt[k];
		}
		*e = 0;
	}
	Text( self, M, ST_H - 30, b, FONT_H, N_SOFT, 0, LEFT, 0 );
}

// ---------------------------------------------------------------- carrinho
static void PaintCart( uptr self ){
	const int W = CART_W, M = INV_M;
	uptr items[INV_COLS * INV_ROWS];
	int scroll, total;
	int n = GatherItems( self, INV_COLS * INV_ROWS, items, &scroll, &total );
	Img( self, 0, 0, "carrinho_bg.bmp" );
	Text( self, M, 14, "Carrinho", TITLE_H, N_INK, 1, LEFT, 0 );
	for( int r = 0; r < INV_ROWS; r++ ){
		for( int c = 0; c < INV_COLS; c++ ){
			int cx = M + c * INV_PITCH, cy = CART_GRID_Y + r * INV_PITCH;
			Img( self, cx, cy, "inv_celula.bmp" );
			int k = r * INV_COLS + c;
			if( k < n ) FN_ITEM_ICON( self, cx + ( INV_CELL - 32 ) / 2 + 4, cy + ( INV_CELL - 32 ) / 2 + 4, items[k], 0, 0 );
		}
	}
	int totalRows = ( total + INV_COLS - 1 ) / INV_COLS;
	ScrollBar( self, W - M + 4, CART_GRID_Y, INV_ROWS * INV_PITCH - 2, INV_ROWS, totalRows, scroll );
	int count = I( G_CART_COUNT ), max = I( G_CART_COUNT + 4 ), weight = I( G_CART_COUNT + 8 ), maxW = I( G_CART_COUNT + 12 );
	const int fy = CART_H - 21;
	{ char b[32]; char* e = CatInt( Cat( b, "Itens " ), count ); e = CatInt( Cat( e, " / " ), max );
	  Text( self, M, fy, b, FONT_H, max > 0 && count >= max ? RGBC( 206, 66, 66 ) : N_SOFT, 0, LEFT, 0 ); }
	if( maxW > 0 ){
		int pct = weight * 100 / maxW;
		u32 wc = pct >= 90 ? RGBC( 206, 66, 66 ) : pct >= 50 ? RGBC( 206, 132, 49 ) : N_SOFT;
		char b[64]; char* e = CatInt( Cat( b, "Peso " ), weight ); e = CatInt( Cat( e, " / " ), maxW ); e = CatInt( Cat( e, " (" ), pct ); Cat( e, "%)" );
		Text( self, W - M, fy, b, FONT_H, wc, 0, RIGHT, 0 );
	}
}

// ---------------------------------------------------------------- pesquisa e filtro (mesma lista)
// texto do título do cliente (estático 0x1009160): a primeira std::string curta e legível dentro dele
static const char* ListTitle( uptr w ){
	uptr head = P( w + 0x50 );
	if( !Ok( head, 8 ) ) return 0;
	uptr node = P( head );
	for( int i = 0; i < 64 && node && node != head && Ok( node, 12 ); i++ ){
		uptr c = P( node + 8 );
		if( Ok( c, 0x190 ) && P( c ) == 0x1009160u ){
			for( int off = 0x60; off < 0x180; off += 4 ){
				u32 size = (u32)I( c + off + 0x10 ), cap = (u32)I( c + off + 0x14 );
				if( size == 0 || size > 40 || cap < size || cap > 256 ) continue;
				const char* t = StdStr( c + off );
				if( !t ) continue;
				int ok = 1;
				for( u32 k = 0; k < size; k++ ) ok = ok && (u8)t[k] >= 0x20;
				if( ok ) return t;
			}
		}
		node = P( node );
	}
	return 0;
}

static void PaintSearch( uptr self ){
	const int W = SR_W, M = SR_M;
	uptr items[SR_ROWS];
	int scroll, total;
	int n = GatherItems( self, SR_ROWS, items, &scroll, &total );
	Img( self, 0, 0, "pesquisa_bg.bmp" );
	int filter = P( self ) == VT_FILTER;
	char title[80];
	const char* nat = filter ? ListTitle( self ) : 0;
	if( filter && nat ){ char* e = Cat( title, "Armaz\xE9m \xB7 " ); Cat( e, nat ); }
	else Cat( title, filter ? "Filtro do armaz\xE9m" : "Pesquisa no armaz\xE9m" );
	Text( self, M, 14, title, TITLE_H, N_INK, 1, LEFT, SR_W - 2 * M - 30 );
	for( int i = 0; i < SR_ROWS; i++ ){
		int y = SR_TOP + i * SR_RH;
		Img( self, M, y, "st_linha.bmp" );
		if( i >= n ) continue;
		FN_ITEM_ICON( self, M + 4, y + 4, items[i], 0, 0 );
		FN_ITEM_NAME( self, M + 40, y + 10, SR_ROW_W - 48, items[i], 0, 0, FONT_H );
	}
	if( n == 0 ) Text( self, M + SR_ROW_W / 2, SR_TOP + 10, "Nenhum item encontrado", FONT_H, N_EMPTY, 0, CENTER, 0 );
	ScrollBar( self, W - M + 2, SR_TOP, SR_ROWS * SR_RH - 4, SR_ROWS, total, scroll );
}

// ---------------------------------------------------------------- remapeamento de cliques (MapPoint das outras janelas)
static int OurRow( int x, int y, int* r ){
	if( x < ST_M || x >= ST_M + ST_ROW_W || y < ST_TOP ) return 0;
	*r = ( y - ST_TOP ) / ST_RH;
	return *r < ST_ROWS && ( y - ST_TOP ) % ST_RH < ST_ROW_H;
}
static int SearchRow( int x, int y, int* r ){
	if( x < SR_M || x >= SR_M + SR_ROW_W || y < SR_TOP ) return 0;
	*r = ( y - SR_TOP ) / SR_RH;
	return *r < SR_ROWS && ( y - SR_TOP ) % SR_RH < SR_ROW_H;
}
static int CartCell( int x, int y, int* c, int* r ){
	if( x < INV_M || y < CART_GRID_Y ) return 0;
	*c = ( x - INV_M ) / INV_PITCH; *r = ( y - CART_GRID_Y ) / INV_PITCH;
	return *c < INV_COLS && *r < INV_ROWS && ( x - INV_M ) % INV_PITCH < INV_CELL && ( y - CART_GRID_Y ) % INV_PITCH < INV_CELL;
}

// a lista do cliente testa células de 32 px (inventário/carrinho) ou a coluna do ícone (armazém 40..71, pesquisa 20..51)
static int MapOther( uptr self, int* x, int* y ){
	uptr vt = P( self );
	int c, r;
	if( vt == VT_CART ){
		if( CartCell( *x, *y, &c, &r ) ){ *x = 0x28 + c * 32 + 16; *y = 0x11 + r * 32 + 16; } else{ *x = -1; *y = -1; }
		return 1;
	}
	if( vt == VT_SEARCH || vt == VT_FILTER ){
		if( SearchRow( *x, *y, &r ) ){ *x = 0x14 + 16; *y = 0x11 + r * 32 + 16; } else{ *x = -1; *y = -1; }
		return 1;
	}
	if( vt == VT_STORAGE ){
		if( OurRow( *x, *y, &r ) ){ *x = 0x28 + 16; *y = 0x11 + r * 32 + 16; } else{ *x = -1; *y = -1; }
		return 1;
	}
	return 0;
}

// clique nas abas do armazém (4 x 2): a janela pergunta o item no ponto
static void StTabClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down );
	s_down = down;
	if( !edge ) return;
	for( int k = 0; k < 8; k++ ){
		int tx = StTabX( k ), ty = StTabY( k );
		if( x >= tx && x < tx + ST_TAB_W && y >= ty && y < ty + ST_TAB_H ){
			uptr vt = P( self );
			( (FnSendMsg)P( vt + 37 * 4 ) )( self, 0, 0x16, k, 0, 0, 0 );
			return;
		}
	}
}

// ---------------------------------------------------------------- pontos de entrada
extern "C" __declspec( dllexport ) void __fastcall StDraw( uptr self, void* ){
	StorageLayout( self );
	PaintStorage( self );
}

extern "C" __declspec( dllexport ) void __fastcall CartDraw( uptr self, void* ){
	static const int OFFS[3] = { 0x9C, 0xA0, 0xD8 };
	ListWindowFix( self, CART_W, CART_H, 7, 8, OFFS, 3, 0xD4 );
	PaintCart( self );
}

extern "C" __declspec( dllexport ) void __fastcall SearchDraw( uptr self, void* ){
	static const int OFFS_SEARCH[3] = { 0xA0, 0xF8, 0xF4 };
	static const int OFFS_FILTER[3] = { 0xA0, 0xF4, 0xF0 };
	if( P( self ) == VT_FILTER ) ListWindowFix( self, SR_W, SR_H, SR_ROWS, 1, OFFS_FILTER, 3, 0 );
	else ListWindowFix( self, SR_W, SR_H, SR_ROWS, 1, OFFS_SEARCH, 3, 0xDC );
	PaintSearch( self );
}

extern "C" __declspec( dllexport ) void* __fastcall StItemAt( uptr self, void*, void* out, int x, int y ){
	if( P( self ) == VT_STORAGE ) StTabClick( self, x, y );
	MapOther( self, &x, &y );
	return ( (FnItemAt)( g_tramp + 48 ) )( self, out, x, y );
}
extern "C" __declspec( dllexport ) void* __fastcall SrItemAt( uptr self, void*, void* out, int x, int y ){
	MapOther( self, &x, &y );
	return ( (FnItemAt)( g_tramp + 64 ) )( self, out, x, y );
}
extern "C" __declspec( dllexport ) void* __fastcall FiItemAt( uptr self, void*, void* out, int x, int y ){
	MapOther( self, &x, &y );
	return ( (FnItemAt)( g_tramp + 80 ) )( self, out, x, y );
}

static void __stdcall StTipPos( int* px, int* py, int x, int y ){
	int r = 0; OurRow( x, y, &r );
	*px = ST_M; *py = ST_TOP + r * ST_RH + 1;
}
static void __stdcall CartTipPos( int* px, int* py, int x, int y ){
	int c = 0, r = 0; CartCell( x, y, &c, &r );
	*px = INV_M + c * INV_PITCH; *py = CART_GRID_Y + r * INV_PITCH + 1;
}
static void __stdcall SearchTipPos( int* px, int* py, int x, int y ){
	int r = 0; SearchRow( x, y, &r );
	*px = SR_M; *py = SR_TOP + r * SR_RH + 1;
}

// posição da dica do item (x/y em [ebp-0x140]/[ebp-0x13C], esi = x, ebx = y, edi = janela)
extern "C" __declspec( dllexport ) __declspec( naked ) void StTipStub(){
	__asm{
		pushad
		push ebx
		push esi
		lea eax, [ebp - 0x13C]
		push eax
		lea eax, [ebp - 0x140]
		push eax
		call StTipPos
		popad
		mov ecx, edi
		push ST_TIP_RET
		ret
	}
}
extern "C" __declspec( dllexport ) __declspec( naked ) void CartTipStub(){
	__asm{
		pushad
		push ebx
		push esi
		lea eax, [ebp - 0x13C]
		push eax
		lea eax, [ebp - 0x140]
		push eax
		call CartTipPos
		popad
		mov ecx, edi
		push CA_TIP_RET
		ret
	}
}
extern "C" __declspec( dllexport ) __declspec( naked ) void SearchTipStub(){
	__asm{
		pushad
		push ebx
		push esi
		lea eax, [ebp - 0x13C]
		push eax
		lea eax, [ebp - 0x140]
		push eax
		call SearchTipPos
		popad
		mov ecx, edi
		push SR_TIP_RET
		ret
	}
}
extern "C" __declspec( dllexport ) __declspec( naked ) void FilterTipStub(){
	__asm{
		pushad
		push ebx
		push esi
		lea eax, [ebp - 0x13C]
		push eax
		lea eax, [ebp - 0x140]
		push eax
		call SearchTipPos
		popad
		mov ecx, edi
		push FI_TIP_RET
		ret
	}
}

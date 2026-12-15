// ======================================================================== Missões (Alt+U)
// Porta de ui.cpp (DrawZeroQuestWindow). Texto das missões lido do GRF (data\codex\quests.txt, já em cp1252, feito por
// gerar_quests.py) pelo objeto de arquivo do próprio cliente (Open 0x565D50 / Read 0x565F80 / Close 0x565660), lista com
// rolagem, seleção e detalhes. As missões do personagem vêm dos pacotes do servidor (0x09F8, 0x09F9, 0x08FE, 0x09FA, 0x02B4, 0x02B7),
// varridos no mesmo stub de recv da Pokédex (QuestScan, chamado por PdxScan).
// A janela é a CUIRenewQuestUI (vtable 0x1029D30): o patch troca só OnDraw (20) e OnLBtnDown (25) dela.
// Incluído por skillwnd.cpp depois de pdx.cpp.
typedef unsigned short u16;
#define VT_QUEST 0x1029D30u
#define FN_MALLOC ( (void*( __cdecl* )( u32 ))0xDA1F45 )
typedef int ( __thiscall *FnFOpen )( void* self, const char* path, int mode, int a, int b );
typedef int ( __thiscall *FnFRead )( void* self, void* buf, u32 n );
typedef void ( __thiscall *FnFClose )( void* self );

enum { QW = 592, QH = 435, Q_LIST_X = 32, Q_LIST_Y = 75, Q_ROW_W = 271, Q_ROW_H = 36, Q_LIST_BOTTOM = 397, Q_INFO_X = 312, Q_INFO_Y = 25, Q_INFO_W = 272, Q_ROWS = 8 };
enum { QH_TAB = 1, QH_ROW, QH_UP, QH_DOWN, QH_SEND };
#define Q_TEXT RGBC( 34, 34, 34 )
#define Q_MUTED RGBC( 110, 118, 134 )
#define Q_NAVY RGBC( 24, 44, 104 )

// ---------------------------------------------------------------- arquivo de textos
static char* g_qBuf;           // quests.txt inteiro (terminado em 0)
static int g_qSize, g_qNum, g_qTried;
static int* g_qId;             // id de cada missão
static int* g_qPos;            // início de cada linha em g_qBuf

static void QLoad(){
	if( g_qTried ) return;
	g_qTried = 1;
	u32 f[16];
	for( int i = 0; i < 16; i++ ) f[i] = 0;
	f[0] = 0xFB2EC4; f[1] = 0xFFFFFFFFu; f[10] = 0xF; // vtable, handle inválido (= lê do GRF), std::string vazia (capacidade 15)
	int ok = (u8)( (FnFOpen)0x565D50 )( f, "codex\\quests.txt", 0, 1, 0 );
	if( !ok ) return;
	int size = (int)f[4];
	if( size <= 0 || size > 0x2000000 ){ ( (FnFClose)0x565660 )( f ); return; }
	char* buf = (char*)FN_MALLOC( size + 2 );
	if( !buf ) return;
	for( int i = 0; i < size + 2; i++ ) buf[i] = 0;
	( (FnFRead)0x565F80 )( f, buf, size );
	( (FnFClose)0x565660 )( f );
	f[0] = 0xFB2EC4;
	( (FnFClose)0x565660 )( f );
	int* ids = (int*)FN_MALLOC( 8192 * 4 );
	int* pos = (int*)FN_MALLOC( 8192 * 4 );
	if( !ids || !pos ) return;
	int n = 0, p = 0;
	while( p < size && n < 8192 ){
		int id = 0, d = 0;
		while( buf[p + d] >= '0' && buf[p + d] <= '9' ){ id = id * 10 + ( buf[p + d] - '0' ); d++; }
		if( d > 0 && buf[p + d] == '\t' ){ ids[n] = id; pos[n] = p; n++; }
		while( p < size && buf[p] != '\n' ) p++;
		p++;
	}
	g_qBuf = buf; g_qSize = size; g_qId = ids; g_qPos = pos; g_qNum = n;
}

// campo f (0 = id, 1 = título, 2 = ícone, 3 = resumo, 4 = descrição) da missão q: início e tamanho
static const char* QField( int q, int f, int* len ){
	const char* s = g_qBuf + g_qPos[q];
	for( ; f > 0; f-- ){ while( *s && *s != '\t' && *s != '\n' ) s++; if( *s == '\t' ) s++; }
	const char* e = s;
	while( *e && *e != '\t' && *e != '\n' && *e != '\r' ) e++;
	*len = (int)( e - s );
	return s;
}

// ---------------------------------------------------------------- missões do personagem (pacotes)
struct QObj { u32 hunt; u16 count, total; char name[24]; };
struct QAct { int id, state; u32 end; int nobj; QObj o[6]; };
#define QA_MAX 48
static QAct* g_qa;
static int g_qaN;
static u8* g_qPend;
static int g_qPendHave, g_qPendNeed;
static int g_qdCalls, g_qdMax, g_qd98, g_qd98ok, g_qd98pend, g_qdBytes;

static u32 U32( const u8* p ){ return (u32)p[0] | ( (u32)p[1] << 8 ) | ( (u32)p[2] << 16 ) | ( (u32)p[3] << 24 ); }
static u32 U16( const u8* p ){ return (u32)p[0] | ( (u32)p[1] << 8 ); }
static int QaInit(){
	if( !g_qa ){
		g_qa = (QAct*)FN_MALLOC( sizeof( QAct ) * QA_MAX );
		if( g_qa ){ u8* z = (u8*)g_qa; for( unsigned i = 0; i < sizeof( QAct ) * QA_MAX; i++ ) z[i] = 0; }
	}
	return g_qa != 0;
}
static QAct* QaFind( int id ){ for( int i = 0; i < g_qaN; i++ ) if( g_qa[i].id == id ) return &g_qa[i]; return 0; }
static void QaDel( int id ){ for( int i = 0; i < g_qaN; i++ ) if( g_qa[i].id == id ){ for( int j = i; j + 1 < g_qaN; j++ ) g_qa[j] = g_qa[j + 1]; g_qaN--; return; } }
static void QaName( QObj* o, const u8* p ){ int i = 0; for( ; i < 23 && p[i]; i++ ) o->name[i] = (char)p[i]; o->name[i] = 0; }
static QAct* QaNew( int id ){
	QAct* q = QaFind( id );
	if( !q ){ if( g_qaN >= QA_MAX ) return 0; q = &g_qa[g_qaN++]; }
	u8* z = (u8*)q; for( unsigned i = 0; i < sizeof( QAct ); i++ ) z[i] = 0;
	q->id = id;
	return q;
}

// ZC_ALL_QUEST_LIST3 (0x09F8): len u16, qtd u32; { id u32, estado u8, tempo u32, prazo u32, nobj u16; { caça u32, raça u32, mob u32, nvmin u16, nvmax u16, atual u16, total u16, nome[24] } }
static int QList( const u8* b, int len ){
	if( len < 8 ) return 0;
	u32 n = U32( b + 4 );
	if( n > QA_MAX ) return 0;
	int p = 8;
	for( u32 k = 0; k < n; k++ ){
		if( p + 15 > len ) return 0;
		int objs = (int)U16( b + p + 13 );
		if( objs > 32 ) return 0;
		p += 15 + 44 * objs;
		if( p > len ) return 0;
	}
	if( p != len || !QaInit() ) return 0;
	g_qaN = 0;
	p = 8;
	for( u32 k = 0; k < n; k++ ){
		QAct* q = QaNew( (int)U32( b + p ) );
		int objs = (int)U16( b + p + 13 );
		if( q ){ q->state = b[p + 4]; q->end = U32( b + p + 9 ); }
		const u8* o = b + p + 15;
		for( int j = 0; j < objs; j++, o += 44 ){
			if( !q || q->nobj >= 6 ) continue;
			QObj* t = &q->o[q->nobj++];
			t->hunt = U32( o ); t->count = (u16)U16( o + 16 ); t->total = (u16)U16( o + 18 ); QaName( t, o + 20 );
		}
		p += 15 + 44 * objs;
	}
	return 1;
}

static QObj* QaHunt( u32 hunt ){
	QAct* q = QaFind( (int)( hunt / 1000 ) );
	if( !q ) return 0;
	for( int i = 0; i < q->nobj; i++ ) if( q->o[i].hunt == hunt ) return &q->o[i];
	return 0;
}

static void QuestScan( const u8* b, int n ){
	if( !QaInit() ) return;
	g_qdCalls++; g_qdBytes += n; if( n > g_qdMax ) g_qdMax = n;
	int i0 = 0;
	if( g_qPendNeed > 0 && g_qPend ){ // continuação de um 0x09F8 que veio cortado
		int take = g_qPendNeed - g_qPendHave;
		if( take > n ) take = n;
		for( int k = 0; k < take; k++ ) g_qPend[g_qPendHave + k] = b[k];
		g_qPendHave += take;
		if( g_qPendHave >= g_qPendNeed ){ QList( g_qPend, g_qPendNeed ); g_qPendNeed = 0; i0 = take; }
	}
	for( int i = i0; i + 6 <= n; i++ ){
		u8 hi = b[i + 1];
		if( hi != 0x09 && hi != 0x08 && hi != 0x02 ) continue;
		int len, p;
		switch( b[i] ){
			case 0xF8: // lista completa
				if( hi != 0x09 ) break;
				len = (int)U16( b + i + 2 );
				if( len < 8 || len > 0x3000 || U32( b + i + 4 ) > QA_MAX ) break;
				g_qd98++;
				if( i + len <= n ){ if( QList( b + i, len ) ){ g_qd98ok++; i += len - 1; } }
				else {
					if( !g_qPend ) g_qPend = (u8*)FN_MALLOC( 0x3000 );
					if( g_qPend ){ g_qd98pend++; g_qPendHave = n - i; g_qPendNeed = len; for( int k = 0; k < g_qPendHave; k++ ) g_qPend[k] = b[i + k]; }
					i = n;
				}
				break;
			case 0xF9: { // missão nova: id u32, estado u8, tempo u32, prazo u32, nobj u16; { caça u32, raça u32, mob u32, nvmin u16, nvmax u16, atual u16, nome[24] }
				if( hi != 0x09 ) break;
				int id = (int)U32( b + i + 2 ), objs = (int)U16( b + i + 15 );
				if( id <= 0 || id > 999999 || b[i + 6] > 2 || objs > 16 || i + 17 + 42 * objs > n ) break;
				QAct* q = QaNew( id );
				if( !q ) break;
				q->state = b[i + 6]; q->end = U32( b + i + 11 );
				for( int j = 0; j < objs && q->nobj < 6; j++ ){
					const u8* o = b + i + 17 + 42 * j;
					QObj* t = &q->o[q->nobj++];
					t->hunt = U32( o ); t->count = (u16)U16( o + 16 ); t->total = 0; QaName( t, o + 18 );
				}
				i += 16 + 42 * objs;
				break; }
			case 0xFE: // progresso de caça: len u16; { caça u32, mob u32, total u16, atual u16 }
				if( hi != 0x08 ) break;
				len = (int)U16( b + i + 2 );
				if( len < 16 || len > 0x400 || ( len - 4 ) % 12 || i + len > n ) break;
				for( p = 4; p + 12 <= len; p += 12 ){ QObj* o = QaHunt( U32( b + i + p ) ); if( o ){ o->total = (u16)U16( b + i + p + 8 ); o->count = (u16)U16( b + i + p + 10 ); } }
				break;
			case 0xFA: // atualização: len u16, qtd u16; { missão u32, caça u32, total u16, atual u16 }
				if( hi != 0x09 ) break;
				len = (int)U16( b + i + 2 );
				if( len < 18 || len > 0x400 || ( len - 6 ) % 12 || i + len > n ) break;
				for( p = 6; p + 12 <= len; p += 12 ){ QObj* o = QaHunt( U32( b + i + p + 4 ) ); if( o ){ o->total = (u16)U16( b + i + p + 8 ); o->count = (u16)U16( b + i + p + 10 ); } }
				break;
			case 0xB4: // missão removida
				if( hi == 0x02 && QaFind( (int)U32( b + i + 2 ) ) ){ QaDel( (int)U32( b + i + 2 ) ); i += 5; }
				break;
			case 0xB7: { // ativa/espera
				if( hi != 0x02 ) break;
				QAct* q = QaFind( (int)U32( b + i + 2 ) );
				if( q && b[i + 6] <= 1 ){ q->state = b[i + 6]; i += 6; }
				break; }
		}
	}
}

// ---------------------------------------------------------------- estado da janela
struct QHitT { int x, y, w, h, kind, val; };
static QHitT g_qHits[24];
static int g_qNHits, g_qSel /* id da missão */, g_qScroll /* em linhas */, g_qTab;
static uptr g_qWnd;

static void QHitAdd( int x, int y, int w, int h, int kind, int val ){
	if( g_qNHits < 24 ){ QHitT* t = &g_qHits[g_qNHits++]; t->x = x; t->y = y; t->w = w; t->h = h; t->kind = kind; t->val = val; }
}

// índice da missão no quests.txt (-1 = sem texto)
static int QText( int id ){ for( int i = 0; i < g_qNum; i++ ) if( g_qId[i] == id ) return i; return -1; }

// data do prazo (UTC-3, sem horário de verão desde 2019)
static void QDate( char* d, u32 t ){
	long s = (long)( t - 3 * 3600u );
	long days = (long)( t / 86400u ); (void)s;
	u32 tt = t - 3 * 3600u; days = (long)( tt / 86400u ); int sec = (int)( tt % 86400u );
	long z = days + 719468, era = z / 146097, doe = z - era * 146097, yoe = ( doe - doe / 1460 + doe / 36524 - doe / 146096 ) / 365;
	long y = yoe + era * 400, doy = doe - ( 365 * yoe + yoe / 4 - yoe / 100 ), mp = ( 5 * doy + 2 ) / 153;
	int dd = (int)( doy - ( 153 * mp + 2 ) / 5 + 1 ), mm = (int)( mp < 10 ? mp + 3 : mp - 9 );
	(void)y;
	char* e = Cat( d, "Prazo: " );
	if( dd < 10 ) *e++ = '0'; e = CatInt( e, dd ); *e++ = '/';
	if( mm < 10 ) *e++ = '0'; e = CatInt( e, mm ); *e++ = ' ';
	int h = sec / 3600, mi = ( sec / 60 ) % 60;
	if( h < 10 ) *e++ = '0'; e = CatInt( e, h ); *e++ = ':';
	if( mi < 10 ) *e++ = '0'; CatInt( e, mi );
}

static void QImg( uptr w, int x, int y, const char* name ){
	char p[64];
	Cat( Cat( p, "quest\\" ), name );
	Img( w, x, y, p );
}

static int QIconKnown( const char* s, int len ){
	static const char* K[] = { "ico_dq", "ico_ep", "ico_ev", "ico_gq", "ico_jq", "ico_lq", "ico_mq", "ico_nq", "ico_sc", "ico_vr" };
	if( len != 6 ) return 0;
	for( int k = 0; k < 10; k++ ){ int i = 0; while( i < 6 && s[i] == K[k][i] ) i++; if( i == 6 ) return 1; }
	return 0;
}

// ---------------------------------------------------------------- texto corrido com cores do cliente (^RRGGBB), quebra por palavra
static int HexV( char c ){ return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

static int QWrap( uptr w, const char* s, int len, int x, int y, int width, int maxY, u32 base ){
	const int LH = FONT_H + 3;
	int cx = x, cy = y;
	u32 cur = base;
	char word[96];
	int wl = 0;
	for( int i = 0; i <= len; i++ ){
		char c = i < len ? s[i] : 0;
		int flush = 0, brk = 0;
		if( c == '^' && i + 6 < len && HexV( s[i + 1] ) >= 0 && HexV( s[i + 6] ) >= 0 ){
			int v[6]; int ok = 1;
			for( int k = 0; k < 6; k++ ){ v[k] = HexV( s[i + 1 + k] ); if( v[k] < 0 ) ok = 0; }
			if( ok ){
				flush = 1;
				int r = v[0] * 16 + v[1], g = v[2] * 16 + v[3], b = v[4] * 16 + v[5];
				// a cor é aplicada depois de descarregar a palavra pendente
				if( wl > 0 ){
					word[wl] = 0;
					int ww = TextW( w, word, wl, FONT_H, 0 );
					if( cx > x && cx + ww > x + width ){ cx = x; cy += LH; }
					if( cy + LH <= maxY ) Text( w, cx, cy, word, FONT_H, cur, 0, LEFT, 0 );
					cx += ww; wl = 0;
				}
				cur = ( r | g | b ) == 0 ? base : RGBC( r, g, b );
				i += 6;
				continue;
			}
		}
		if( c == '<' ){ // marcas <NAVI>, </NAVI>, <INFO>...</INFO>
			if( s[i + 1] == 'I' && s[i + 2] == 'N' ){ int j = i; while( j + 7 < len && !( s[j] == '<' && s[j + 1] == '/' && s[j + 2] == 'I' ) ) j++; i = j + 6; }
			else { while( i < len && s[i] != '>' ) i++; }
			continue;
		}
		if( c == '\\' && i + 1 < len && s[i + 1] == 'n' ){ flush = 1; brk = 1; i++; }
		else if( c == ' ' || c == 0 ) flush = 1;
		else if( wl < 90 ) word[wl++] = c;
		if( flush ){
			if( wl > 0 ){
				word[wl] = 0;
				int ww = TextW( w, word, wl, FONT_H, 0 );
				if( cx > x && cx + ww > x + width ){ cx = x; cy += LH; }
				if( cy + LH <= maxY ) Text( w, cx, cy, word, FONT_H, cur, 0, LEFT, 0 );
				cx += ww; wl = 0;
			}
			if( c == ' ' ) cx += 4;
			if( brk ){ cx = x; cy += LH; }
		}
	}
	return cy + LH - y;
}

// ---------------------------------------------------------------- desenho
#define Q_CLOSE_X 36
#define Q_CLOSE_Y ( QH - 30 )
// O fechar é o filho 0x101FE54 que o cliente põe em (327, 442) (ou onde já o pusemos); outros da mesma classe (lupa da busca) saem.
// Procurado a cada desenho: a janela é recriada a cada abertura (às vezes no mesmo endereço), então nada fica guardado.
static void QuestLayout( uptr w ){
	if( I( w + 0x14 ) != QW || I( w + 0x18 ) != QH ){ if( !ResizeSurface( w, QW, QH ) ) return; }
	uptr close = 0, head = P( w + 0x50 );
	if( Ok( head, 8 ) ){
		uptr node = P( head );
		for( int i = 0; i < 64 && node && node != head && Ok( node, 12 ); i++ ){
			uptr c = P( node + 8 );
			if( Ok( c, 0x24 ) && P( c ) == 0x101FE54u ){
				int cx = I( c + 0x1C ), cy = I( c + 0x20 );
				if( ( cx == 327 && cy == 442 ) || ( cx == Q_CLOSE_X && cy == Q_CLOSE_Y ) ){ close = c; break; }
			}
			node = P( node );
		}
	}
	Keep keep[1];
	keep[0].vt = 0x101FE54; keep[0].image = 0; keep[0].x = Q_CLOSE_X; keep[0].y = Q_CLOSE_Y; keep[0].w = 64; keep[0].h = 22; keep[0].only = close ? close : 1;
	g_layoutHide = 1;
	LayoutChildren( w, keep, 1 );
	g_layoutHide = 0;
}

static void PaintQuest( uptr self ){
	QLoad();
	QaInit();
	g_qWnd = self; g_qNHits = 0;
	QImg( self, 0, 0, "bg.bmp" );
	static const char* TABS[3] = { "tab_active.bmp", "tab_news.bmp", "tab_inactive.bmp" };
	QImg( self, 1, 24, TABS[g_qTab] );
	for( int t = 0; t < 3; t++ ) QHitAdd( 1, 24 + t * 119, 28, 119, QH_TAB, t );
	TextOutl( self, 40, 5, "Miss\xF5" "es", 14, RGBC( 255, 255, 255 ), RGBC( 40, 70, 150 ), LEFT );
	Text( self, 40, 31, "Todas", FONT_H, Q_TEXT, 0, LEFT, 70 );
	Text( self, 139, 31, "Buscar...", FONT_H, Q_MUTED, 0, LEFT, 110 );
#ifdef DEBUG_Q
	{ char b[100]; char* e = CatInt( Cat( b, "c=" ), g_qdCalls ); e = CatInt( Cat( e, " max=" ), g_qdMax ); e = CatInt( Cat( e, " tot=" ), g_qdBytes ); e = CatInt( Cat( e, " f8=" ), g_qd98 ); e = CatInt( Cat( e, " ok=" ), g_qd98ok ); CatInt( Cat( e, " pend=" ), g_qd98pend ); Text( self, 150, 7, b, 11, RGBC( 255, 255, 0 ), 0, LEFT, 0 ); }
	if( g_qa ) for( int i = 0; i < g_qaN && i < 5; i++ ){ char b[100]; char* e = CatInt( Cat( b, "id=" ), g_qa[i].id ); e = CatInt( Cat( e, " st=" ), g_qa[i].state ); e = CatInt( Cat( e, " n=" ), g_qa[i].nobj ); e = CatInt( Cat( e, " end=" ), (int)g_qa[i].end ); if( g_qa[i].nobj > 0 ){ e = CatInt( Cat( e, " h=" ), (int)g_qa[i].o[0].hunt ); e = CatInt( Cat( e, " c=" ), g_qa[i].o[0].count ); CatInt( Cat( e, " t=" ), g_qa[i].o[0].total ); } Text( self, 150, 20 + i * 12, b, 11, RGBC( 255, 255, 0 ), 0, LEFT, 0 ); }
#endif
	int rows[QA_MAX], n = 0;
	if( g_qa && g_qTab != 1 ) for( int i = 0; i < g_qaN; i++ ) if( ( g_qTab == 0 ) == ( g_qa[i].state == 1 ) ) rows[n++] = i;
	{ char b[48]; Cat( CatInt( Cat( b, g_qTab == 1 ? "Novidades (" : g_qTab == 2 ? "Miss\xF5" "es em espera (" : "Miss\xF5" "es em andamento (" ), n ), ")" ); Text( self, 37, 56, b, FONT_H, Q_NAVY, 0, LEFT, 236 ); }
	int selRow = -1;
	for( int r = 0; r < n; r++ ) if( g_qa[rows[r]].id == g_qSel ) selRow = r;
	if( selRow < 0 && n > 0 ){ selRow = 0; g_qSel = g_qa[rows[0]].id; }
	int maxScroll = n > Q_ROWS ? n - Q_ROWS : 0;
	if( g_qScroll > maxScroll ) g_qScroll = maxScroll;
	if( g_qScroll < 0 ) g_qScroll = 0;
	if( n == 0 ) Text( self, Q_LIST_X + Q_ROW_W / 2, Q_LIST_Y + 14, "Nenhuma miss\xE3o.", FONT_H, Q_MUTED, 0, CENTER, 0 );
	for( int r = 0; r < Q_ROWS && g_qScroll + r < n; r++ ){
		const QAct* a = &g_qa[rows[g_qScroll + r]];
		int y = Q_LIST_Y + r * Q_ROW_H, sel = a->id == g_qSel, len, ti = QText( a->id );
		QImg( self, Q_LIST_X, y, sel ? "img_quest_bg_selected.bmp" : "img_quest_bg_unselected.bmp" );
		char b[120]; b[0] = 0;
		if( ti >= 0 ){
			const char* ic = QField( ti, 2, &len );
			int dot = 0; while( dot < len && ic[dot] != '.' ) dot++;
			if( QIconKnown( ic, dot ) ){ char nm[24]; for( int k = 0; k < 6; k++ ) nm[k] = ic[k]; Cat( nm + 6, g_qTab == 2 ? "_inactive.bmp" : ".bmp" ); QImg( self, Q_LIST_X + 4, y + 6, nm ); }
			const char* t = QField( ti, 1, &len );
			if( len > 110 ) len = 110;
			for( int k = 0; k < len; k++ ) b[k] = t[k];
			b[len] = 0;
		}else CatInt( Cat( b, "Miss\xE3o " ), a->id );
		Text( self, Q_LIST_X + 36, y + 4, b, FONT_H, sel ? Q_NAVY : Q_TEXT, 0, LEFT, Q_ROW_W - 42 );
		if( a->nobj > 0 ){
			int done = 0; for( int k = 0; k < a->nobj; k++ ) if( a->o[k].total > 0 && a->o[k].count >= a->o[k].total ) done++;
			char s[40]; Cat( CatInt( Cat( CatInt( s, done ), "/" ), a->nobj ), " objetivos" );
			Text( self, Q_LIST_X + 36, y + 19, s, FONT_H, Q_MUTED, 0, LEFT, Q_ROW_W - 42 );
		}else if( ti >= 0 ){
			const char* t = QField( ti, 3, &len );
			if( len > 110 ) len = 110;
			for( int k = 0; k < len; k++ ) b[k] = t[k];
			b[len] = 0;
			Text( self, Q_LIST_X + 36, y + 19, b, FONT_H, Q_MUTED, 0, LEFT, Q_ROW_W - 42 );
		}
		QImg( self, Q_LIST_X, y + Q_ROW_H - 1, "img_quest_line.bmp" );
		QHitAdd( Q_LIST_X, y, Q_ROW_W, Q_ROW_H, QH_ROW, a->id );
	}
	if( maxScroll > 0 ){
		int listH = Q_LIST_BOTTOM - Q_LIST_Y;
		int th = listH * Q_ROWS / n; if( th < 20 ) th = 20;
		int ty = Q_LIST_Y + ( listH - th ) * g_qScroll / maxScroll;
		Fill( self, 304, ty, 5, th, RGBC( 150, 170, 210 ) );
		QHitAdd( 302, Q_LIST_Y, 10, ty - Q_LIST_Y, QH_UP, 0 );
		QHitAdd( 302, ty + th, 10, Q_LIST_BOTTOM - ty - th, QH_DOWN, 0 );
	}
	if( selRow >= 0 ){
		const QAct* a = &g_qa[rows[selRow]];
		int len, dx = Q_INFO_X + 8, dw = Q_INFO_W - 18, dy = Q_INFO_Y + 9, ti = QText( a->id );
		char b[120]; b[0] = 0;
		if( ti >= 0 ){ const char* t = QField( ti, 1, &len ); if( len > 110 ) len = 110; for( int k = 0; k < len; k++ ) b[k] = t[k]; b[len] = 0; }
		else CatInt( Cat( b, "Miss\xE3o " ), a->id );
		Text( self, dx, dy, b, 14, Q_NAVY, 0, LEFT, dw );
		dy += 34;
		const int bottom = Q_LIST_BOTTOM - 4;
		if( a->nobj > 0 ){
			Text( self, dx, dy, "Objetivos", FONT_H, Q_NAVY, 0, LEFT, 0 );
			dy += 15;
			for( int k = 0; k < a->nobj; k++ ){
				const QObj* o = &a->o[k];
				u32 col = o->total > 0 && o->count >= o->total ? RGBC( 40, 140, 60 ) : Q_TEXT;
				Text( self, dx + 8, dy, o->name, FONT_H, col, 0, LEFT, dw - 70 );
				char c[24]; Cat( CatInt( Cat( CatInt( c, o->count ), " / " ), o->total ), "" );
				Text( self, dx + dw, dy, c, FONT_H, col, 0, RIGHT, 0 );
				dy += 15;
			}
			dy += 6;
		}
		if( a->end > 0 ){ char d[40]; QDate( d, a->end ); Text( self, dx, dy, d, FONT_H, RGBC( 190, 60, 50 ), 0, LEFT, 0 ); dy += 18; }
		if( ti >= 0 ){
			const char* sm = QField( ti, 3, &len );
			if( len > 0 ) dy += QWrap( self, sm, len, dx, dy, dw, bottom, Q_NAVY ) + 6;
			const char* ds = QField( ti, 4, &len );
			QWrap( self, ds, len, dx, dy, dw, bottom, Q_TEXT );
		}
	}
	if( g_qTab != 1 ){ // mandar para espera / andamento
		char nm[40]; Cat( Cat( nm, g_qTab == 0 ? "btn_inactive" : "btn_active" ), selRow >= 0 ? "_normal.bmp" : "_disabled.bmp" );
		QImg( self, QW - 96 - 12, QH - 32, nm );
		if( selRow >= 0 ) QHitAdd( QW - 96 - 12, QH - 32, 96, 27, QH_SEND, 0 );
	}
}

// ---------------------------------------------------------------- cliques
static void QuestClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down );
	s_down = down;
	if( !edge || g_qWnd != self ) return;
	for( int k = 0; k < g_qNHits; k++ ){
		const QHitT* h = &g_qHits[k];
		if( x < h->x || x >= h->x + h->w || y < h->y || y >= h->y + h->h ) continue;
		switch( h->kind ){
			case QH_TAB: g_qTab = h->val; g_qScroll = 0; g_qSel = 0; break;
			case QH_ROW: g_qSel = h->val; break;
			case QH_UP: g_qScroll -= Q_ROWS; break;
			case QH_DOWN: g_qScroll += Q_ROWS; break;
			case QH_SEND: if( g_qSel > 0 ){ u8 p[7] = { 0xB6, 0x02, 0, 0, 0, 0, 0 }; *(int*)( p + 2 ) = g_qSel; p[6] = g_qTab == 2 ? 1 : 0; SendPkt( p, 7 ); } break; // CZ_ACTIVE_QUEST
		}
		Invalidate( self );
		return;
	}
}

// OnDraw da CUIRenewQuestUI (entrada 20 da vtable)
extern "C" __declspec( dllexport ) void __fastcall QuestDraw( uptr self, void* ){
	QuestLayout( self );
	PaintQuest( self );
}

// OnLBtnDown (entrada 25): nossos controles; o resto (título, fechar) vai para a rotina original
extern "C" __declspec( dllexport ) void __fastcall QuestLBtn( uptr self, void*, int x, int y ){
	QuestClick( self, x, y );
	if( y < 22 && x >= 28 && x < QW - 28 ) y = 4; // faixa do título: arrastar a janela (a barra nativa saiu)
	FN_PET_BASE_LBTN( self, x, y );
}

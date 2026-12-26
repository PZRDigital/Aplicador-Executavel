// Alt+S do NexusRO como código embutido direto no NexusRO.exe (patch de WARP), sem DLL.
// Porta de CharSelectPanorama: charwnd.cpp (SkillDraw/SkillHit/SkillInList/SkillButtonsStub), ui.cpp (PaintSkillWindow),
// game.cpp (ReadSkillView, FixSkillButtons, SubstituteSkillWindow). Sem CRT, sem SEH, sem globais com construtor.
// Compilar com build.cmd; tools\gerar_patch.py transforma o bloco em Scripts\Patches\SkillWindowHexed.qjs.
typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned int uptr; // exe de 32 bits

// memcpy/memset que o compilador gera para laços (sem CRT); sem otimização para não virarem recursão
extern "C" {
#pragma optimize( "", off )
#pragma function( memcpy, memset )
void* memcpy( void* d, const void* s, unsigned n ){ u8* a = (u8*)d; const u8* b = (const u8*)s; while( n-- ) *a++ = *b++; return d; }
void* memset( void* d, int c, unsigned n ){ u8* a = (u8*)d; while( n-- ) *a++ = (u8)c; return d; }
#pragma optimize( "", on )
}

// ---------------------------------------------------------------- acesso à memória do cliente
static inline int I( uptr a ){ return *(int*)a; }
static inline uptr P( uptr a ){ return *(uptr*)a; }
static inline void Set( uptr a, int v ){ *(int*)a = v; }

// ---------------------------------------------------------------- rotinas do cliente (NexusRO.exe 2025-06-04)
typedef void ( __thiscall *FnBitmap )( uptr w, int x, int y, uptr res, int key );
typedef void ( __thiscall *FnFill )( uptr w, int x, int y, int cw, int ch, u32 color );
typedef void ( __thiscall *FnText )( uptr w, int x, int y, const char* s, int len, int font, int height, u32 color, int bold, int italic );
typedef void* ( __thiscall *FnTxtCtor )( void* h, uptr surf );
typedef void ( __thiscall *FnTxtFont )( void* h, int a, int height, int bold, int italic );
typedef void* ( __thiscall *FnTxtExtent )( void* h, int* sz, const char* s, int len, int cp );
typedef void ( __thiscall *FnTxtDtor )( void* h );
typedef void* ( __cdecl *FnResMgr )();
typedef uptr ( __thiscall *FnResGet )( void* mgr, const char* path );
typedef const char* ( __thiscall *FnSkillName )( uptr node8 );
typedef int ( __thiscall *FnSkillSp )( uptr node8, int level );
typedef void ( __thiscall *FnSkillIcon )( uptr mgr, int res, char* buf );
typedef int ( __thiscall *FnSkillUseLv )( uptr mgr, int id );
typedef uptr ( __cdecl *FnCreateSurface )( int w, int h, int one );
typedef void ( __thiscall *FnVoid )( uptr self );
typedef void ( __thiscall *FnVoid1 )( uptr self, int a );
typedef int ( __thiscall *FnSetImage )( uptr btn, const char* path, int state, int z );
typedef void ( __thiscall *FnSendMsg )( uptr w, void* p, int msg, int a, int b, int c, int d );

#define FN_BITMAP ((FnBitmap)0xA061F0)
#define FN_FILL ((FnFill)0xA063F0)
#define FN_TEXT ((FnText)0xA0E280)
#define FN_TXT_CTOR ((FnTxtCtor)0x5369C0)
#define FN_TXT_FONT ((FnTxtFont)0x539560)
#define FN_TXT_EXTENT ((FnTxtExtent)0x539AA0)
#define FN_TXT_DTOR ((FnTxtDtor)0x536CF0)
#define FN_RESMGR ((FnResMgr)0xA786D0)
#define FN_RESMGR_GET ((FnResGet)0xA75820)
#define FN_SKILL_NAME ((FnSkillName)0x7384E0)
#define FN_SKILL_SP ((FnSkillSp)0x738410)
#define FN_SKILL_ICON ((FnSkillIcon)0xD44CF0)
#define FN_SKILL_USELV ((FnSkillUseLv)0xD44D10)
#define FN_CREATE_SURFACE ((FnCreateSurface)0x553450)
#define FN_SKILL_LAYOUT ((FnVoid)0x973E70)
#define FN_SKILL_BUTTONS ((FnVoid)0x973FF0)
#define FN_SET_IMAGE ((FnSetImage)0x82CF60)
#define MGR_SKILLS 0x15D3120u
#define G_SKILL_LISTMODE 0x15D31B4u
#define G_SKILL_LIST_SPECIAL 0x15D3140u
#define SK_BUTTONS_RET 0x9742E6u

#include "dados.h" // JOBS / TREE (gerar_dados.py): classe anterior e habilidades por classe, para o nome das abas
typedef const char* ( __thiscall *FnJobName )( uptr session, int job, int sex ); // CSession::GetJobName(job, sexo; -1 = o do personagem)
#define FN_JOB_NAME ((FnJobName)0xD42490)
#define S_JOB 0x15D4728u
#define S_JOB_LEVEL 0x15D4758u

// ---------------------------------------------------------------- medidas (ui.hpp)
enum { SK_W = 420, SK_H = 452, SK_M = 20, SK_TOP = 82, SK_RH = 36, SK_ROW_W = 372, SK_ROW_H = 32, SK_ROWS = 9 };
enum { SK_TAB_Y = 44, SK_TAB_H = 26, SK_TAB_GAP = 6, FONT_H = 12, TITLE_H = 14 };
enum { LEFT = 0, CENTER = 1, RIGHT = 2 };
#define RGBC( r, g, b ) ( (u32)( ( r ) | ( ( g ) << 8 ) | ( ( b ) << 16 ) ) )
#define N_INK RGBC( 41, 41, 41 )
#define N_SOFT RGBC( 74, 74, 74 )
#define N_EMPTY RGBC( 173, 173, 165 )
#define N_TRACK RGBC( 222, 222, 214 )
#define N_BASE RGBC( 115, 148, 206 )
#define N_GREEN RGBC( 66, 148, 74 )

// caminho das imagens: data\texture\<유저인터페이스>\codex\<nome> (a parte coreana é cp949)
static const char CODEX_DIR[] = "\xC0\xAF\xC0\xFA\xC0\xCE\xC5\xCD\xC6\xE4\xC0\xCC\xBD\xBA\\codex\\";

// ---------------------------------------------------------------- texto
static int StrLen( const char* s ){ int n = 0; while( s[n] ) n++; return n; }

static char* Cat( char* d, const char* s ){ while( *s ) *d++ = *s++; *d = 0; return d; }

static char* CatInt( char* d, int v ){
	char t[12]; int n = 0;
	if( v < 0 ){ *d++ = '-'; v = -v; }
	do{ t[n++] = (char)( '0' + v % 10 ); v /= 10; }while( v );
	while( n ) *d++ = t[--n];
	*d = 0;
	return d;
}

// ---------------------------------------------------------------- desenho (UIWindow do cliente)
static int TextW( uptr w, const char* s, int len, int height, int bold ){
	uptr surf = P( w + 0x24 );
	if( !surf || len <= 0 ) return 0;
	__declspec( align( 8 ) ) u8 helper[0x40];
	int i;
	for( i = 0; i < 0x40; i++ ) helper[i] = 0;
	int sz[2] = { 0, 0 };
	FN_TXT_CTOR( helper, surf );
	FN_TXT_FONT( helper, 0, height, bold, 0 );
	int cp = *(int*)( helper + 0x14 );
	FN_TXT_EXTENT( helper, sz, s, len, cp );
	FN_TXT_DTOR( helper );
	return sz[0];
}

static void Fill( uptr w, int x, int y, int cw, int ch, u32 color ){
	const int W = I( w + 0x14 ), H = I( w + 0x18 );
	if( x < 0 ){ cw += x; x = 0; }
	if( y < 0 ){ ch += y; y = 0; }
	if( x + cw > W ) cw = W - x;
	if( y + ch > H ) ch = H - y;
	if( cw <= 0 || ch <= 0 ) return;
	FN_FILL( w, x, y, cw, ch, color );
}

static uptr GetRes( const char* path ){
	void* mgr = FN_RESMGR();
	return mgr ? FN_RESMGR_GET( mgr, path ) : 0;
}

static void BitmapRes( uptr w, int x, int y, uptr res ){
	if( !res ) return;
	const int W = I( w + 0x14 ), H = I( w + 0x18 );
	const int bw = I( res + 0x114 ), bh = I( res + 0x118 );
	if( x < 0 || y < 0 || x + bw > W || y + bh > H ) return;
	FN_BITMAP( w, x, y, res, 1 ); // 1 = magenta transparente
}

// imagem da pasta codex\ (nome relativo)
static void Img( uptr w, int x, int y, const char* name ){
	char path[200];
	Cat( Cat( path, CODEX_DIR ), name );
	BitmapRes( w, x, y, GetRes( path ) );
}

static void Text( uptr w, int x, int y, const char* s, int height, u32 color, int bold, int align, int maxWidth ){
	char buf[160];
	int len = StrLen( s );
	if( len <= 0 || len > 150 ) return;
	int i;
	for( i = 0; i <= len; i++ ) buf[i] = s[i];
	int tw = ( align != LEFT || maxWidth > 0 ) ? TextW( w, buf, len, height, bold ) : 0;
	if( maxWidth > 0 && tw > maxWidth ){ // corta com reticências
		while( len > 1 ){
			buf[len] = '.'; buf[len + 1] = '.'; buf[len + 2] = '.'; buf[len + 3] = 0;
			if( TextW( w, buf, len + 3, height, bold ) <= maxWidth ) break;
			len--;
		}
		buf[len] = '.'; buf[len + 1] = '.'; buf[len + 2] = '.'; buf[len + 3] = 0;
		len += 3;
		tw = TextW( w, buf, len, height, bold );
	}
	if( align == RIGHT ) x -= tw;
	else if( align == CENTER ) x -= tw / 2;
	if( x < 0 || y < 0 || x + tw > I( w + 0x14 ) || y >= I( w + 0x18 ) ) return;
	FN_TEXT( w, x, y, buf, len, 0, height, color, bold, 0 );
}

// ---------------------------------------------------------------- dados da janela de habilidades (game.cpp)
static int TabCount( uptr w ){
	uptr tc = P( w + 0x94 );
	if( !tc ) return 0;
	uptr b = P( tc + 0xB4 ), e = P( tc + 0xB8 );
	if( e < b ) return 0;
	return (int)( ( e - b ) / 24 );
}

static uptr SkillListPtr( uptr w, int tab, int tabCount ){
	return tab == tabCount - 1 ? G_SKILL_LIST_SPECIAL : w + 0x25C + tab * 8;
}

static int Visible( uptr c ){
	return c && (int)I( c + 0x1C ) > -150;
}

static int TabWidth( int n ){
	static const int ws[3] = { 112, 86, 70 };
	for( int k = 0; k < 3; k++ ) if( n > 0 && n * ws[k] + ( n - 1 ) * SK_TAB_GAP <= SK_W - 2 * SK_M ) return ws[k];
	return 70;
}

// abas com habilidades (ou a atual): devolve quantas e preenche tabs[] e firsts[] (primeira habilidade da aba, 0 = vazia)
static int ShownTabs( uptr w, int tab, int tabCount, int* tabs, int* firsts ){
	int n = 0;
	for( int t = 0; t < tabCount && n < 16; t++ ){
		uptr l = SkillListPtr( w, t, tabCount );
		u32 cnt = (u32)I( l + 4 );
		if( cnt > 0 || t == tab ){
			int id = 0;
			uptr h = P( l ), first = h ? P( h ) : 0;
			if( cnt > 0 && h && first && first != h ) id = I( first + 0x10 );
			if( firsts ) firsts[n] = id;
			tabs[n++] = t;
		}
	}
	return n;
}

// classe anterior (tabela JOBS); -1 se não houver
static int ParentOf( int job ){
	for( int i = 0; JOBS[i] != 0xFFFF; i += 2 ) if( JOBS[i] == job ) return JOBS[i + 1];
	return -1;
}

// a classe tem essa habilidade na árvore (tabela TREE)?
static int TreeHas( int job, int skill ){
	for( int i = 0; TREE[i] != 0xFFFF; ){
		int j = TREE[i], n = TREE[i + 1];
		if( j == job ){
			for( int k = 0; k < n; k++ ) if( TREE[i + 2 + k] == skill ) return 1;
			return 0;
		}
		i += 2 + n;
	}
	return 0;
}

static const char* JobName( int job ){
	const char* s = FN_JOB_NAME( MGR_SKILLS, job, -1 );
	return s && s[0] ? s : "";
}

// rótulo da aba: a classe (da linhagem do personagem) que tem a primeira habilidade dela
static void TabLabel( char* out, int tab, int tabCount, int firstSkill, int job ){
	int chain[8], n = 0;
	for( int j = job, guard = 0; guard < 8; guard++ ){
		chain[n++] = j;
		int p = ParentOf( j );
		if( p < 0 || p == j ) break;
		j = p;
	}
	if( firstSkill ){
		for( int i = 0; i < n; i++ ){
			if( !TreeHas( chain[i], firstSkill ) ) continue;
			int j = chain[i];
			if( ( j == 0 || j == 4001 || j == 4023 ) && i > 0 ) j = chain[i - 1]; // as do aprendiz vêm junto com as da primeira classe
			const char* nm = JobName( j );
			if( nm[0] ){ Cat( out, nm ); return; }
		}
	}
	if( tab == tabCount - 1 || firstSkill == 0 ){ Cat( out, "Outras" ); return; }
	char* e = CatInt( out, tab + 1 );
	Cat( e, "\xAA" " Classe" ); // 1ª Classe (cp1252)
}

// ---------------------------------------------------------------- PaintSkillWindow
static void PaintSkill( uptr self ){
	const int W = SK_W, M = SK_M;
	int tab = I( self + 0x238 ), scroll = I( self + 0x23C ), hover = I( self + 0x234 ), points = I( self + 0x250 );
	int tabCount = TabCount( self );
	int tabs[16], firsts[16];
	int nTabs = ShownTabs( self, tab, tabCount, tabs, firsts );
	int job = I( S_JOB ), jobLevel = I( S_JOB_LEVEL );
	Img( self, 0, 0, "habilidades_bg.bmp" );
	Text( self, M, 16, "Habilidades", TITLE_H, N_INK, 1, LEFT, 0 );
	{ // classe e nível de classe, no canto (como a DLL)
		char b[96];
		char* e = Cat( b, JobName( job ) );
		e = Cat( e, " \xB7 Nv. classe " );
		CatInt( e, jobLevel );
		Text( self, W - 48, 18, b, FONT_H, N_SOFT, 0, RIGHT, 0 );
	}
	// abas
	const int TW = TabWidth( nTabs );
	char tabImg[24], tabImgOn[24], lbl[24];
	{ char* e = Cat( tabImg, "sk_aba" ); e = CatInt( e, TW ); Cat( e, ".bmp" ); e = Cat( tabImgOn, "sk_aba" ); e = CatInt( e, TW ); Cat( e, "_on.bmp" ); }
	for( int k = 0; k < nTabs; k++ ){
		int t = tabs[k], tx = M + k * ( TW + SK_TAB_GAP );
		if( tx + TW > W - M ) break;
		int on = t == tab;
		Img( self, tx, SK_TAB_Y, on ? tabImgOn : tabImg );
		TabLabel( lbl, t, tabCount, firsts[k], job );
		Text( self, tx + TW / 2, SK_TAB_Y + ( SK_TAB_H - FONT_H ) / 2 - 1, lbl, FONT_H, N_INK, on, CENTER, TW - 10 );
	}
	// linhas
	uptr lst = SkillListPtr( self, tab, tabCount ), head = P( lst ), node = head ? P( head ) : 0;
	int total = I( lst + 4 );
	int row = 0;
	for( int i = 0; i < 400 && node && node != head && row < SK_ROWS; i++ ){
		if( i >= scroll ){
			int id = I( node + 0x10 ), inf = I( node + 0x14 ), level = I( node + 0x18 ), maxLevel = I( node + 0x30 ), res = I( node + 0x28 );
			const char* nm = FN_SKILL_NAME( node + 8 );
			char icon[260];
			icon[0] = 0;
			FN_SKILL_ICON( MGR_SKILLS, res, icon );
			int useLevel = FN_SKILL_USELV( MGR_SKILLS, id );
			if( useLevel <= 0 || useLevel > level ) useLevel = level;
			int sp = level > 0 ? FN_SKILL_SP( node + 8, useLevel ) : 0;
			uptr left = P( self + 0xD0 + row * 4 );
			int arrows = Visible( left );
			int y = SK_TOP + row * SK_RH;
			int isHover = hover == scroll + row;
			Img( self, M, y, isHover ? "sk_linha_on.bmp" : "sk_linha.bmp" );
			if( icon[0] ){ uptr r = GetRes( icon ); BitmapRes( self, M + 6, y + 4, r ); }
			int learned = level > 0;
			int ty = y + ( SK_ROW_H - FONT_H ) / 2 - 1;
			if( nm ) Text( self, M + 38, ty, nm, FONT_H, learned ? N_INK : N_EMPTY, learned, LEFT, 148 );
			int maxLv = maxLevel > 0 ? maxLevel : level;
			char lv[40];
			{ char* e = Cat( lv, "Nv " );
			  if( arrows ){ e = CatInt( e, useLevel ); e = Cat( e, "/" ); CatInt( e, level ); }
			  else{ e = CatInt( e, level ); e = Cat( e, "/" ); CatInt( e, maxLv ); } }
			Text( self, M + 232, ty, lv, FONT_H, learned ? N_SOFT : N_EMPTY, 0, CENTER, 60 );
			if( learned && inf == 0 ) Text( self, M + 282, ty, "Passiva", FONT_H, N_SOFT, 0, LEFT, 0 );
			else if( learned && sp > 0 ){ char b[24]; CatInt( Cat( b, "Sp: " ), sp ); Text( self, M + 282, ty, b, FONT_H, N_SOFT, 0, LEFT, 0 ); }
			row++;
		}
		node = P( node );
	}
	// rolagem
	if( total > SK_ROWS ){
		int trackH = SK_ROWS * SK_RH - 4, th = trackH * SK_ROWS / total;
		if( th < 20 ) th = 20;
		int den = total - SK_ROWS; if( den < 1 ) den = 1;
		int ty = SK_TOP + ( trackH - th ) * scroll / den;
		Fill( self, W - M + 6, SK_TOP, 3, trackH, N_TRACK );
		Fill( self, W - M + 6, ty, 3, th, N_BASE );
	}
	if( points > 0 ){
		char b[64];
		char* e = Cat( b, "Voc\xEA tem " ); e = CatInt( e, points );
		Cat( e, points == 1 ? " ponto de habilidade" : " pontos de habilidade" );
		Text( self, W - M, SK_H - 30, b, FONT_H, N_GREEN, 0, RIGHT, 0 );
	}
}

// ---------------------------------------------------------------- janela: tamanho, botões
static int ResizeSurface( uptr w, int width, int height ){
	uptr old = P( w + 0x24 );
	uptr surf = FN_CREATE_SURFACE( width, height, 1 );
	if( !surf ) return 0;
	Set( w + 0x24, (int)surf );
	Set( w + 0x14, width );
	Set( w + 0x18, height );
	if( old ){
		uptr vt = P( old );
		( (FnVoid1)P( vt ) )( old, 1 );
	}
	uptr wvt = P( w );
	( (FnVoid)P( wvt + 38 * 4 ) )( w );
	return 1;
}

static void Place( uptr c, int x, int y ){
	if( !c ) return;
	Set( c + 0x1C, x );
	Set( c + 0x20, y );
}

static void Restyle( uptr c, const char* normal, const char* over, int w, int h ){
	if( !c ) return;
	char a[200], b[200];
	Cat( Cat( a, CODEX_DIR ), normal );
	Cat( Cat( b, CODEX_DIR ), over );
	// ja esta com a nossa imagem: nao troca de novo (cada FN_SET_IMAGE procura o arquivo nos GRFs e no disco; a janela se
	// reorganiza muitas vezes na troca de classe e o cliente travava por segundos)
	if( I( c + 0x14 ) == w && I( c + 0x18 ) == h && (u32)I( c + 0xBC + 0x10 ) <= 260u ){
		const char* cur = I( c + 0xBC + 0x14 ) >= 16 ? (const char*)P( c + 0xBC ) : (const char*)( c + 0xBC );
		int k = 0;
		while( a[k] && cur[k] == a[k] ) k++;
		if( !a[k] && !cur[k] ) return;
	}
	FN_SET_IMAGE( c, a, 0, 0 );
	FN_SET_IMAGE( c, b, 1, 0 );
	FN_SET_IMAGE( c, b, 2, 0 );
	if( I( c + 0x14 ) != w || I( c + 0x18 ) != h ) ResizeSurface( c, w, h );
}

static void FixButtons( uptr w ){
	const int x0 = SK_M;
	for( int i = 0; i < 10; i++ ){ // "+" (cliente: 0x4E, 34 + 32 * linha)
		uptr c = P( w + 0xA8 + i * 4 );
		if( !c ) continue;
		Restyle( c, "sk_mais.bmp", "sk_mais_on.bmp", 16, 16 );
		int x = I( c + 0x1C ), y = I( c + 0x20 );
		if( x == 0x4E ) Place( c, x0 + SK_ROW_W - 24, SK_TOP + ( ( y - 34 ) / 32 ) * SK_RH + 8 );
	}
	for( int i = 0; i < 42; i++ ){ // setas de nível (cliente: 0x70 / 0xC0, 48 + 32 * linha)
		uptr l = P( w + 0xD0 + i * 4 ), r = P( w + 0x178 + i * 4 );
		if( l ){
			Restyle( l, "sk_esq.bmp", "sk_esq.bmp", 11, 11 );
			int x = I( l + 0x1C ), y = I( l + 0x20 );
			if( x == 0x70 ) Place( l, x0 + 190, SK_TOP + ( ( y - 48 ) / 32 ) * SK_RH + 11 );
		}
		if( r ){
			Restyle( r, "sk_dir.bmp", "sk_dir.bmp", 11, 11 );
			int x = I( r + 0x1C ), y = I( r + 0x20 );
			if( x == 0xC0 ) Place( r, x0 + 262, SK_TOP + ( ( y - 48 ) / 32 ) * SK_RH + 11 );
		}
	}
	uptr c = P( w + 0xA4 );
	if( c ){ Restyle( c, "fechar.bmp", "fechar_on.bmp", 19, 19 ); Place( c, SK_W - 37, 10 ); }   // fechar
	Place( P( w + 0xA0 ), -10000, -10000 );                                                      // minimizar
	c = P( w + 0x220 ); if( c ){ Restyle( c, "sk_aplicar.bmp", "sk_aplicar_on.bmp", 76, 24 ); Place( c, x0, SK_H - 36 ); }
	c = P( w + 0x224 ); if( c ){ Restyle( c, "sk_cancelar.bmp", "sk_cancelar_on.bmp", 76, 24 ); Place( c, x0 + 82, SK_H - 36 ); }
	Place( P( w + 0x228 ), -10000, -10000 ); // "Descrições"
	Place( P( w + 0x22C ), -10000, -10000 ); // redimensionar
	Place( P( w + 0x98 ), -10000, -10000 );  // barra de rolagem (a roda continua mandando para ela)
	Place( P( w + 0x94 ), -10000, -10000 );  // abas verticais (as nossas ficam no topo)
	// "base" da barra de título: filhos com imagem "sys_base"
	uptr head = P( w + 0x50 ), node = head ? P( head ) : 0;
	uptr closeBtn = P( w + 0xA4 );
	uptr btnVt = closeBtn ? P( closeBtn ) : 0; // só os filhos da classe do botão "fechar" têm a imagem em +0xBC
	for( int i = 0; i < 200 && btnVt && node && node != head; i++ ){
		uptr ch = P( node + 8 );
		if( ch && P( ch ) == btnVt && (u32)I( ch + 0xBC + 0x10 ) <= 260u ){
			// std::string da imagem do botão em ch+0xBC (SSO: texto no próprio objeto se capacidade < 16)
			const char* s = I( ch + 0xBC + 0x14 ) >= 16 ? (const char*)P( ch + 0xBC ) : (const char*)( ch + 0xBC );
			int found = 0;
			for( int k = 0; s[k] && k < 200 && !found; k++ )
				if( s[k] == 's' && s[k+1] == 'y' && s[k+2] == 's' && s[k+3] == '_' && s[k+4] == 'b' && s[k+5] == 'a' && s[k+6] == 's' && s[k+7] == 'e' ) found = 1;
			if( found ) Place( ch, -10000, -10000 );
		}
		node = P( node );
	}
}

// a janela nativa fica do tamanho da nossa: só o modo lista, área da lista para o cálculo do cliente, superfície nova
static int g_busy;
static void Substitute( uptr w ){
	if( g_busy ) return;
	g_busy = 1;
	int changed = 0;
	if( I( G_SKILL_LISTMODE ) == 0 ){ Set( G_SKILL_LISTMODE, 1 ); changed = 1; }
	const int wantBottom = SK_H - 30 - SK_ROWS * 32 - 8;
	if( I( w + 0x24C ) != wantBottom || I( w + 0x248 ) != SK_TOP ){ Set( w + 0x24C, wantBottom ); Set( w + 0x248, SK_TOP ); changed = 1; }
	if( I( w + 0x14 ) != SK_W || I( w + 0x18 ) != SK_H ){
		if( !ResizeSurface( w, SK_W, SK_H ) ){ g_busy = 0; return; }
		changed = 1;
	}
	if( changed ){
		FN_SKILL_LAYOUT( w );
		FN_SKILL_BUTTONS( w );
	}
	g_busy = 0;
}

// ---------------------------------------------------------------- pontos de entrada (detours no NexusRO.exe)
static int RowAt( int x, int y ){
	if( x < SK_M || x >= SK_M + SK_ROW_W || y < SK_TOP || y >= SK_TOP + SK_ROWS * SK_RH ) return -1;
	int row = ( y - SK_TOP ) / SK_RH;
	if( y - SK_TOP - row * SK_RH >= SK_ROW_H ) return -1;
	return row;
}

typedef short ( __stdcall *FnKeyState )( int vk );
#define IAT_GETASYNCKEYSTATE 0xFA1658u // user32!GetAsyncKeyState na tabela de imports do cliente

// clique nas abas do topo (o cliente chama o teste de acerto da lista com o mouse na janela)
static void TabClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down ); // so com o botao apertado agora (a chamada vem do tratador do clique); bit 0 cobre o clique rapido
	s_down = down;
	if( !edge || y < SK_TAB_Y || y >= SK_TAB_Y + SK_TAB_H ) return;
	int tab = I( self + 0x238 ), tabCount = TabCount( self );
	int tabs[16];
	int n = ShownTabs( self, tab, tabCount, tabs, 0 );
	const int TW = TabWidth( n );
	for( int k = 0; k < n; k++ ){
		int tx = SK_M + k * ( TW + SK_TAB_GAP );
		if( x >= tx && x < tx + TW ){
			uptr vt = P( self );
			( (FnSendMsg)P( vt + 37 * 4 ) )( self, 0, 0x16, tabs[k], 0, 0, 0 );
			return;
		}
	}
}

extern "C" __declspec( dllexport ) void __fastcall SkillDraw( uptr self, void* ){
	if( I( self + 0x14 ) != SK_W || I( self + 0x18 ) != SK_H ){ Substitute( self ); }
	PaintSkill( self );
	*(u8*)( self + 0x255 ) = 0; // como o original (já desenhado)
}

extern "C" __declspec( dllexport ) int __fastcall SkillHit( uptr self, void*, int x, int y ){
	int row = RowAt( x, y );
	if( row < 0 ) return -1;
	int scroll = I( self + 0x23C ), cols = I( self + 0x240 );
	return ( scroll + row ) * ( cols > 0 ? cols : 1 );
}

extern "C" __declspec( dllexport ) int __fastcall SkillInList( uptr self, void*, int x, int y ){
	TabClick( self, x, y ); // o tratador do clique (0x9737D0) pergunta isto primeiro; as abas ficam fora da lista
	return RowAt( x, y ) >= 0;
}

static void __stdcall SkillButtons( uptr self ){
	Substitute( self );
	FixButtons( self );
}

// fim do posicionamento dos botões do cliente (0x973FF0): os nossos lugares, depois o original
extern "C" __declspec( dllexport ) __declspec( naked ) void SkillButtonsStub(){
	__asm{
		pushad
		push edi
		call SkillButtons
		popad
		mov ecx, dword ptr [ebp - 0x0C]
		mov dword ptr fs:[0], ecx
		push SK_BUTTONS_RET
		ret
	}
}

// ======================================================================== inventário (Alt+E)
// Porta de charwnd.cpp (InvDraw/InvItemAt/InvIndexAt/InvTipStub), ui.cpp (PaintInventoryWindow), game.cpp (SubstituteInventoryWindow).
enum { INV_W = 326, INV_H = 352, INV_M = 16, INV_COLS = 8, INV_ROWS = 7, INV_CELL = 34, INV_PITCH = 36 };
enum { INV_GRID_Y = 74, INV_TAB_Y = 40, INV_TAB_W = 69, INV_TAB_H = 24, INV_TAB_GAP = 6 };
#define VT_ITEMWND 0x101D3E0u
#define FN_ITEM_ICON ((FnItemIcon)0x870030)
#define FN_INV_SCROLL ((FnVoid)0x94B4E0) // rolagem (linhas visíveis x total)
#define INV_TIP_RET 0x9485B3u
#define S_ZENY 0x15D47F0u
#define S_MAX_WEIGHT 0x15D47FCu
#define S_WEIGHT 0x15D4800u
typedef void ( __thiscall *FnItemIcon )( uptr w, int x, int y, uptr info, int a, int b );

// trampolins das rotinas nativas (início copiado + jmp de volta): o patch do WARP os grava aqui
extern "C" __declspec( dllexport ) u8 g_tramp[96] = { 0 };

static const char* g_invTabs[4] = { "Itens", "Equip.", "Etc", "Favoritos" };

static char* CatThousands( char* d, int v ){ // 999978800 -> 999.978.800
	char t[16]; int n = 0;
	if( v < 0 ){ *d++ = '-'; v = -v; }
	do{ t[n++] = (char)( '0' + v % 10 ); v /= 10; if( v && n % 4 == 3 ) t[n++] = '.'; }while( v );
	while( n ) *d++ = t[--n];
	*d = 0;
	return d;
}

static void InvLayout( uptr w ){
	int changed = 0;
	if( I( w + 0x14 ) != INV_W || I( w + 0x18 ) != INV_H ){
		if( !ResizeSurface( w, INV_W, INV_H ) ) return;
		changed = 1;
	}
	if( I( w + 0xC0 ) != INV_COLS || I( w + 0xBC ) != INV_ROWS ){ Set( w + 0xC0, INV_COLS ); Set( w + 0xBC, INV_ROWS ); changed = 1; }
	if( changed ) FN_INV_SCROLL( w );
	uptr c = P( w + 0xDC );
	if( c && I( c + 0x14 ) != 19 ){ Restyle( c, "fechar.bmp", "fechar_on.bmp", 19, 19 ); }
	if( c ) Place( c, INV_W - 35, 10 );
	static const int OFF[10] = { 0x9C, 0xA0, 0xD4, 0xD8, 0xF8, 0xF4, 0xFC, 0x100, 0x104, 0x10C };
	for( int k = 0; k < 10; k++ ){
		uptr b = P( w + OFF[k] );
		if( b && I( b + 0x1C ) != -10000 ) Place( b, -10000, -10000 );
	}
}

static void PaintInv( uptr self ){
	const int W = INV_W, M = INV_M;
	int scroll = I( self + 0xB8 ), cols = I( self + 0xC0 ), rows = I( self + 0xBC ), tab = I( self + 0xEC );
	if( cols <= 0 || rows <= 0 || cols > 16 || rows > 32 ) return;
	if( scroll < 0 ) scroll = 0;
	Img( self, 0, 0, "inventario_bg.bmp" );
	Text( self, M, 14, "Invent\xE1rio", TITLE_H, N_INK, 1, LEFT, 0 );
	{ char b[32]; char* e = CatThousands( b, I( S_ZENY ) ); e[0] = ' '; e[1] = 'z'; e[2] = 0;
	  Text( self, W - 44, 14 + ( TITLE_H - FONT_H ) / 2, b, FONT_H, N_BASE, 1, RIGHT, W - 140 ); }
	for( int k = 0; k < 4; k++ ){
		int tx = M + k * ( INV_TAB_W + INV_TAB_GAP ), on = tab == k;
		Img( self, tx, INV_TAB_Y, on ? "inv_aba_on.bmp" : "inv_aba.bmp" );
		Text( self, tx + INV_TAB_W / 2, INV_TAB_Y + ( INV_TAB_H - FONT_H ) / 2 - 1, g_invTabs[k], FONT_H, N_INK, on, CENTER, INV_TAB_W - 8 );
	}
	// itens da aba (lista do próprio cliente), na ordem da grade nativa
	uptr items[INV_COLS * INV_ROWS];
	int n = 0, total = 0;
	uptr head = P( self + 0xC8 ), node = head ? P( head ) : 0;
	for( int k = 0; node && node != head && k < 2000; k++ ){
		if( total >= scroll * cols && n < INV_COLS * INV_ROWS ) items[n++] = node + 8;
		total++;
		node = P( node );
	}
	for( int r = 0; r < INV_ROWS; r++ ){
		for( int c = 0; c < INV_COLS; c++ ){
			int cx = M + c * INV_PITCH, cy = INV_GRID_Y + r * INV_PITCH;
			Img( self, cx, cy, "inv_celula.bmp" );
			int k = r * INV_COLS + c;
			if( k < n ) FN_ITEM_ICON( self, cx + ( INV_CELL - 32 ) / 2 + 4, cy + ( INV_CELL - 32 ) / 2 + 4, items[k], 0, 0 );
		}
	}
	int totalRows = ( total + INV_COLS - 1 ) / INV_COLS, gridH = INV_ROWS * INV_PITCH - 2;
	if( totalRows > INV_ROWS ){
		int th = gridH * INV_ROWS / totalRows; if( th < 20 ) th = 20;
		int den = totalRows - INV_ROWS; if( den < 1 ) den = 1;
		int ty = INV_GRID_Y + ( gridH - th ) * scroll / den;
		Fill( self, W - M + 4, INV_GRID_Y, 3, gridH, N_TRACK );
		Fill( self, W - M + 4, ty, 3, th, N_BASE );
	}
	// rodapé: itens da aba e peso
	int fy = INV_H - 21;
	{ char b[24]; CatInt( Cat( b, "Itens " ), total ); Text( self, M, fy, b, FONT_H, N_SOFT, 0, LEFT, 0 ); }
	int weight = I( S_WEIGHT ), maxW = I( S_MAX_WEIGHT );
	if( maxW > 0 ){
		int pct = weight * 100 / maxW; // sem 64 bits (o bloco não tem CRT)
		u32 wc = pct >= 90 ? RGBC( 206, 66, 66 ) : pct >= 50 ? RGBC( 206, 132, 49 ) : N_SOFT;
		char b[64];
		char* e = CatInt( Cat( b, "Peso " ), weight / 10 ); e = CatInt( Cat( e, " / " ), maxW / 10 ); e = CatInt( Cat( e, " (" ), pct ); Cat( e, "%)" );
		Text( self, W - M, fy, b, FONT_H, wc, 0, RIGHT, 0 );
	}
}

extern "C" __declspec( dllexport ) void __fastcall InvDraw( uptr self, void* ){
	if( I( self + 0x14 ) != INV_W || I( self + 0x18 ) != INV_H || I( self + 0xC0 ) != INV_COLS || I( self + 0xBC ) != INV_ROWS ) InvLayout( self );
	else InvLayout( self ); // filhos fora da vista / "fechar" no lugar
	PaintInv( self );
}

// célula da nossa grade em (x, y)?
static int OurCell( int x, int y, int* c, int* r ){
	if( x < INV_M || y < INV_GRID_Y ) return 0;
	*c = ( x - INV_M ) / INV_PITCH; *r = ( y - INV_GRID_Y ) / INV_PITCH;
	return *c < INV_COLS && *r < INV_ROWS && ( x - INV_M ) % INV_PITCH < INV_CELL && ( y - INV_GRID_Y ) % INV_PITCH < INV_CELL;
}

// a grade nativa testa células de 32 px a partir de (0x28, 0x11): a célula nossa vira o centro da equivalente; fora = (-1, -1)
static int MapOther( uptr self, int* x, int* y ); // carrinho, armazém, pesquisa e filtro (storage.cpp)
static void MapPoint( uptr self, int* x, int* y ){
	if( P( self ) != VT_ITEMWND ){ MapOther( self, x, y ); return; }
	int c, r;
	if( OurCell( *x, *y, &c, &r ) ){ *x = 0x28 + c * 32 + 16; *y = 0x11 + r * 32 + 16; }
	else{ *x = -1; *y = -1; }
}

// clique nas abas do topo (a janela as testa junto com o índice da célula)
static void InvTabClick( uptr self, int x, int y ){
	static int s_down;
	short st = ( (FnKeyState)P( IAT_GETASYNCKEYSTATE ) )( 1 );
	int down = ( st & 0x8000 ) != 0;
	int edge = down && ( ( st & 1 ) != 0 || !s_down ); // so com o botao apertado agora (a chamada vem do tratador do clique); bit 0 cobre o clique rapido
	s_down = down;
	if( !edge || y < INV_TAB_Y || y >= INV_TAB_Y + INV_TAB_H ) return;
	for( int k = 0; k < 4; k++ ){
		int tx = INV_M + k * ( INV_TAB_W + INV_TAB_GAP );
		if( x >= tx && x < tx + INV_TAB_W ){
			uptr vt = P( self );
			( (FnSendMsg)P( vt + 37 * 4 ) )( self, 0, 0x16, k, 0, 0, 0 );
			return;
		}
	}
}

typedef void* ( __thiscall *FnItemAt )( uptr self, void* out, int x, int y );
typedef int ( __thiscall *FnIndexAt )( uptr self, int x, int y );

extern "C" __declspec( dllexport ) void* __fastcall InvItemAt( uptr self, void*, void* out, int x, int y ){
	if( P( self ) == VT_ITEMWND ) InvTabClick( self, x, y ); // o clique (0x946090) pergunta o item no ponto; as abas ficam fora da grade
	MapPoint( self, &x, &y );
	return ( (FnItemAt)( g_tramp + 0 ) )( self, out, x, y );
}
extern "C" __declspec( dllexport ) void* __fastcall InvItemAt2( uptr self, void*, void* out, int x, int y ){
	MapPoint( self, &x, &y );
	return ( (FnItemAt)( g_tramp + 16 ) )( self, out, x, y );
}
extern "C" __declspec( dllexport ) int __fastcall InvIndexAt( uptr self, void*, int x, int y ){
	if( P( self ) == VT_ITEMWND ) InvTabClick( self, x, y );
	MapPoint( self, &x, &y );
	return ( (FnIndexAt)( g_tramp + 32 ) )( self, x, y );
}

static void __stdcall InvTipPos( int* px, int* py, int x, int y ){
	int c = 0, r = 0;
	OurCell( x, y, &c, &r );
	*px = INV_M + c * INV_PITCH;
	*py = INV_GRID_Y + r * INV_PITCH + 1;
}

// 0x948588: esi = x, ebx = y (da janela), edi = janela; a posição da dica vai para [ebp-0x140], [ebp-0x13C]
extern "C" __declspec( dllexport ) __declspec( naked ) void InvTipStub(){
	__asm{
		pushad
		push ebx
		push esi
		lea eax, [ebp - 0x13C]
		push eax
		lea eax, [ebp - 0x140]
		push eax
		call InvTipPos
		popad
		mov ecx, edi
		push INV_TIP_RET
		ret
	}
}

// ======================================================================== Alt+Q
extern "C" int _fltused = 0; // double sem CRT
#include "equip.cpp"
#include "storage.cpp"
#include "pdx.cpp"
#include "quest.cpp"

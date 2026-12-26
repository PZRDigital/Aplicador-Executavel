// Aplicador NexusRO: embute a interface NexusRO (login, seleção e criação) no executável hexed (gerado pelo WARP).
// O resultado vai para "Aplicados\<data>\" ao lado do aplicador: NexusRO.exe, pronto para copiar no cliente.
// A char.grf e a nexus_hexed.grf (ao lado do aplicador) são inseridas direto na nexus_custom.grf do cliente.
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <wincrypt.h>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "embutir.hpp"
#include "grf.hpp"
#include "resource.h"

#pragma comment( lib, "comctl32.lib" )
#pragma comment( lib, "comdlg32.lib" )
#pragma comment( lib, "shell32.lib" )
#pragma comment( lib, "shlwapi.lib" )
#pragma comment( lib, "gdiplus.lib" )
#pragma comment( lib, "advapi32.lib" )
#pragma comment( linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"" )

namespace {
	// ---------------------------------------------------------------- tema NexusRO (claro: areia, azul e grafite; janelas sobre a Ilha do Nexus)
	const COLORREF FUNDO = RGB( 94, 115, 147 ), PAINEL = RGB( 239, 239, 231 ), CAMPO = RGB( 255, 255, 255 ), TOPO = RGB( 246, 246, 241 );
	const COLORREF BORDA = RGB( 206, 206, 198 ), LINHA = RGB( 214, 214, 206 ), PASSAR = RGB( 232, 237, 246 );
	const COLORREF AZUL = RGB( 115, 148, 206 ), AZUL_ESCURO = RGB( 82, 114, 176 ), AZUL_FUNDO = RGB( 62, 90, 142 ), AZUL_TEXTO = RGB( 70, 99, 154 );
	const COLORREF TEXTO = RGB( 41, 41, 41 ), TEXTO_2 = RGB( 74, 74, 74 ), APAGADO = RGB( 95, 95, 89 ), DESLIGADO = RGB( 160, 160, 152 );
	const COLORREF BRANCO = RGB( 255, 255, 255 );

	enum { ID_ENTRADA = 1001, ID_PROCURAR, ID_APLICAR, ID_ABRIR, ID_LOG, ID_OPCAO = 1100 };
	const int W = 720, H = 1024;
	const int Y_APLICAR = 786, Y_REGISTRO = 848;

	// ---------------------------------------------------------------- alterações (caixas de seleção)
	struct Opcao {
		unsigned bit;
		const wchar_t* nome;
		const wchar_t* desc;
		bool marcada;
		HWND h;
	};
	Opcao g_opcoes[] = {
		{ embutir::LOGIN, L"Tela de login", L"Servidores, login e \"conectando\" no tema", true, nullptr },
		{ embutir::SELECAO, L"Seleção de personagem", L"Mapa 3D panorâmico, lista, ficha e balão", true, nullptr },
		{ embutir::CRIACAO, L"Criação de personagem", L"Painéis novos e prévia no mapa", true, nullptr },
		{ embutir::CHAVE, L"Chave Personalizada/Original", L"O jogador pode voltar à seleção original", true, nullptr },
		{ embutir::COMBATE, L"Postura de combate", L"Selecionado em guarda e com golpe", true, nullptr },
		{ embutir::FADE, L"Transição rápida", L"Troca de mapa e @refresh sem demora", true, nullptr },
		{ embutir::STATUS, L"Interface (tema principal)", L"HP, buffs, minimapa, chat e atalhos", true, nullptr },
		{ embutir::ITEM, L"Janela de item", L"Descrição do item no tema", true, nullptr },
		{ embutir::EQUIP, L"Equipamentos", L"Alt+Q com atributos e informações", true, nullptr },
		{ embutir::INVENTARIO, L"Inventário", L"Alt+E com abas, busca e grade", true, nullptr },
		{ embutir::HABILIDADES, L"Habilidades", L"Alt+S em árvore por classe", true, nullptr },
		{ embutir::MENU, L"Menu", L"Menu de ícones do Ragnarok Zero", true, nullptr },
		{ embutir::QUESTS, L"Quests", L"Alt+U no estilo do Ragnarok Zero", true, nullptr },
		{ embutir::POKEDEX, L"Pokédex", L"Alt+J (pet) como Pokédex animada", true, nullptr },
		{ embutir::LGP, L"LGP (marcações no chão)", L"@lgp, @aoes, @square e @circle", true, nullptr },
	};
	const int N_OPCOES = sizeof( g_opcoes ) / sizeof( g_opcoes[0] );

	bool OpcaoAtiva( int i ){
		// criação, chave e combate dependem da seleção
		if( g_opcoes[i].bit & ( embutir::CRIACAO | embutir::CHAVE | embutir::COMBATE ) ){
			return g_opcoes[1].marcada;
		}
		return true;
	}

	unsigned Alteracoes(){
		unsigned f = 0;
		for( int i = 0; i < N_OPCOES; i++ ) if( g_opcoes[i].marcada && OpcaoAtiva( i ) ) f |= g_opcoes[i].bit;
		return f;
	}

	std::wstring NomesAlteracoes( unsigned f ){
		std::wstring s;
		for( const Opcao& o : g_opcoes ) if( f & o.bit ) s += ( s.empty() ? L"" : L", " ) + std::wstring( o.nome );
		return s.empty() ? L"(nenhuma)" : s;
	}

	HWND g_wnd, g_entrada, g_procurar, g_aplicar, g_abrir, g_log;
	HFONT g_titulo, g_sub, g_rotulo, g_texto, g_botao, g_botaoGrande, g_mono;
	HBRUSH g_brPainel, g_brFundo;
	Gdiplus::Image* g_logo = nullptr;
	Gdiplus::Image* g_fundo = nullptr;
	int g_hover = 0;
	std::wstring g_ultimaPasta;

	std::wstring PastaDoApp(){
		wchar_t p[MAX_PATH] = {};
		GetModuleFileNameW( nullptr, p, MAX_PATH );
		wchar_t* b = wcsrchr( p, L'\\' );
		if( b ) b[1] = 0;
		return p;
	}
	std::wstring PastaAplicados(){ return PastaDoApp() + L"Aplicados\\"; }
	bool Existe( const std::wstring& p ){ return GetFileAttributesW( p.c_str() ) != INVALID_FILE_ATTRIBUTES; }

	bool Ler( const std::wstring& p, std::vector<unsigned char>& out ){
		HANDLE h = CreateFileW( p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr );
		if( h == INVALID_HANDLE_VALUE ) return false;
		LARGE_INTEGER t;
		GetFileSizeEx( h, &t );
		out.resize( (size_t)t.QuadPart );
		DWORD lido = 0;
		bool ok = ReadFile( h, out.data(), (DWORD)out.size(), &lido, nullptr ) && lido == out.size();
		CloseHandle( h );
		return ok;
	}

	bool Gravar( const std::wstring& p, const void* d, size_t n ){
		HANDLE h = CreateFileW( p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr );
		if( h == INVALID_HANDLE_VALUE ) return false;
		DWORD esc = 0;
		bool ok = WriteFile( h, d, (DWORD)n, &esc, nullptr ) && esc == n;
		CloseHandle( h );
		return ok;
	}

	bool Recurso( int id, const unsigned char*& p, DWORD& n ){
		HRSRC r = FindResourceW( nullptr, MAKEINTRESOURCEW( id ), RT_RCDATA );
		if( !r ) return false;
		p = static_cast<const unsigned char*>( LockResource( LoadResource( nullptr, r ) ) );
		n = SizeofResource( nullptr, r );
		return p && n;
	}

	std::wstring DataInterface(){
		const unsigned char* p;
		DWORD n;
		if( !Recurso( IDR_INTERFACE, p, n ) ) return L"?";
		auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>( p + reinterpret_cast<const IMAGE_DOS_HEADER*>( p )->e_lfanew );
		time_t t = nt->FileHeader.TimeDateStamp;
		tm lt;
		localtime_s( &lt, &t );
		wchar_t b[64];
		wcsftime( b, 64, L"%d/%m/%Y %H:%M", &lt );
		return b;
	}

	// ---------------------------------------------------------------- trabalho
	// nexus_custom.grf que recebe a interface: a que está ao lado do executável escolhido ou a do aplicador.ini
	std::wstring GrfDestino( const std::wstring& entrada ){
		size_t b = entrada.find_last_of( L"\\/" );
		std::wstring p = ( b == std::wstring::npos ? L"" : entrada.substr( 0, b + 1 ) ) + L"nexus_custom.grf";
		if( Existe( p ) ) return p;
		wchar_t v[MAX_PATH * 2] = {};
		GetPrivateProfileStringW( L"grf", L"nexus_custom", L"", v, _countof( v ), ( PastaDoApp() + L"aplicador.ini" ).c_str() );
		return v;
	}

	// Gera Aplicados\<data>\NexusRO.exe (+ instruções) e insere a interface na nexus_custom.grf. Devolve a pasta em "pasta".
	bool Executar( const std::wstring& entrada, bool inserirGrf, unsigned alteracoes, std::wstring& pasta, void ( *log )( const std::wstring&, int ) ){
		log( L"Executável hexed: " + entrada, 0 );
		log( L"Alterações: " + NomesAlteracoes( alteracoes ), 0 );
		if( !( alteracoes & ~embutir::GUARDIAO ) ){
			log( L"Marque pelo menos uma alteração.", 2 );
			return false;
		}
		// confere a GRF antes de gerar, para não sair executável novo com dados antigos
		std::wstring destino;
		std::vector<grf::Origem> origens;
		if( inserirGrf ){
			destino = GrfDestino( entrada );
			if( destino.empty() || !Existe( destino ) ){
				log( L"nexus_custom.grf não encontrada" + ( destino.empty() ? L"" : L" em " + destino ) + L". Informe o caminho dela em aplicador.ini, seção [grf], nexus_custom=", 2 );
				return false;
			}
			if( !grf::Livre( destino ) ){ log( L"Feche o jogo e aplique de novo: a " + destino + L" está em uso.", 2 ); return false; }
			origens = { { PastaDoApp() + L"char.grf", "data\\charselect\\" }, { PastaDoApp() + L"nexus_hexed.grf", "" } };
			for( const auto& o : origens ) if( !Existe( o.caminho ) ){ log( L"Arquivo da interface não encontrado: " + o.caminho, 2 ); return false; }
		}
		std::vector<unsigned char> exe, out;
		const unsigned char* pd;
		DWORD nd;
		if( !Ler( entrada, exe ) ){ log( L"Não foi possível ler o executável escolhido.", 2 ); return false; }
		if( !Recurso( IDR_INTERFACE, pd, nd ) ){ log( L"Interface não encontrada dentro do aplicador.", 2 ); return false; }
		std::vector<unsigned char> dll( pd, pd + nd );
		std::wstring motivo;
		if( !embutir::RetirarSprites( exe, motivo ) ){ log( motivo, 2 ); return false; }
		embutir::Resultado r = embutir::Aplicar( exe, dll, alteracoes, out );
		for( const auto& l : r.log ) log( l, 0 );
		if( !r.ok ){ log( r.mensagem, 2 ); return false; }
		// sprites HD: vai em todo executável gerado
		bool hd = false;
		if( !Recurso( IDR_SPRITES, pd, nd ) ) motivo = L"correção não encontrada dentro do aplicador";
		else hd = embutir::AplicarSprites( out, std::vector<unsigned char>( pd, pd + nd ), motivo );
		if( hd ) log( L"Correção dos sprites HD incluída.", 0 );
		else log( L"ATENÇÃO: gerado SEM a correção dos sprites HD: " + motivo + L". Com as GRFs HD, os personagens sairão grandes.", 1 );

		wchar_t data[64];
		time_t t = time( nullptr );
		tm lt;
		localtime_s( &lt, &t );
		wcsftime( data, 64, L"%Y-%m-%d %Hh%Mm%Ss", &lt );
		CreateDirectoryW( PastaAplicados().c_str(), nullptr );
		pasta = PastaAplicados() + data + L"\\";
		if( !CreateDirectoryW( pasta.c_str(), nullptr ) ){ log( L"Não foi possível criar a pasta " + pasta, 2 ); return false; }
		if( !Gravar( pasta + L"NexusRO.exe", out.data(), out.size() ) ){ log( L"Não foi possível gravar o NexusRO.exe.", 2 ); return false; }
		log( L"NexusRO.exe gerado.", 0 );
		if( inserirGrf ){
			grf::Resultado g = grf::Inserir( destino, origens );
			if( !g.ok ){ log( L"A interface NÃO foi inserida na " + destino + L": " + g.mensagem + L". A GRF continua como estava.", 2 ); return false; }
			log( L"Interface inserida na " + destino + L": " + std::to_wstring( g.novos ) + L" novos, " + std::to_wstring( g.trocados ) + L" atualizados, "
				+ std::to_wstring( g.retirados ) + L" retirados, " + std::to_wstring( g.iguais ) + L" já estavam iguais.", 0 );
			std::wstring antiga = destino.substr( 0, destino.find_last_of( L"\\/" ) + 1 ) + L"char.grf";
			if( Existe( antiga ) ) log( L"Há uma char.grf na pasta do cliente. Ela tem prioridade sobre a nexus_custom.grf: tire-a de lá.", 1 );
		}
		std::wstring leia =
			L"COMO INSTALAR\r\n"
			L"=============\r\n\r\n"
			L"Copie o NexusRO.exe desta pasta para a pasta do cliente, substituindo o existente.\r\n\r\n"
			+ ( inserirGrf ? L"As imagens e os dados da interface já foram inseridos em:\r\n  " + destino + L"\r\n"
				: std::wstring( L"As imagens e os dados da interface NÃO foram inseridos na nexus_custom.grf (opção /semgrf).\r\n" ) ) +
			L"Não deixe uma char.grf na pasta do cliente: ela teria prioridade sobre a nexus_custom.grf.\r\n\r\n"
			L"Alterações aplicadas neste executável:\r\n";
		for( const Opcao& o : g_opcoes ){
			leia += std::wstring( ( alteracoes & o.bit ) ? L"  [x] " : L"  [ ] " ) + o.nome + L"\r\n";
		}
		leia += hd ? L"  [x] Sprites HD (sempre incluída)\r\n" : L"  [ ] Sprites HD (NÃO entrou neste executável)\r\n";
		leia += L"\r\nNão é preciso nenhuma .dll. Se houver uma d3d9.dll ou codex_ui.dll antiga da interface\r\n"
			L"na pasta do cliente, apague-as.\r\n";
		leia += L"\r\nGUARDIÃO\r\n"
			L"O Guardião é o guardiao.dll (fica ao lado do NexusRO.exe, não é gerado por este aplicativo). Sem ele o jogo não abre.\r\n"
			L"Grave a chave nele com tools\\guardiao_chave.py e regenere o manifesto de arquivos.\r\n";
		{
			int n = WideCharToMultiByte( CP_UTF8, 0, leia.c_str(), (int)leia.size(), nullptr, 0, nullptr, nullptr );
			std::string u( n, '\0' );
			WideCharToMultiByte( CP_UTF8, 0, leia.c_str(), (int)leia.size(), &u[0], n, nullptr, nullptr );
			u.insert( 0, "\xEF\xBB\xBF" );
			Gravar( pasta + L"COMO INSTALAR.txt", u.data(), u.size() );
		}
		log( L"Pronto! Copie o NexusRO.exe da pasta para o cliente, substituindo o atual.", 3 );
		log( pasta, 3 );
		return true;
	}

	// ---------------------------------------------------------------- janela
	struct Linha { std::wstring texto; int tipo; };
	std::vector<Linha> g_linhas;

	void LogJanela( const std::wstring& s, int tipo ){
		const wchar_t* pre[] = { L"•  ", L"!  ", L"✕  ", L"✓  " };
		int n = GetWindowTextLengthW( g_log );
		SendMessageW( g_log, EM_SETSEL, n, n );
		SendMessageW( g_log, EM_REPLACESEL, FALSE, (LPARAM)( pre[tipo] + s + L"\r\n" ).c_str() );
		g_linhas.push_back( { s, tipo } );
	}

	std::wstring Texto( HWND h ){
		int n = GetWindowTextLengthW( h );
		std::wstring s( n, L'\0' );
		GetWindowTextW( h, &s[0], n + 1 );
		return s;
	}

	HFONT Fonte( const wchar_t* face, int px, int peso ){
		return CreateFontW( -px, 0, 0, 0, peso, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
			CLEARTYPE_QUALITY, DEFAULT_PITCH, face );
	}

	void Retangulo( HDC dc, RECT r, COLORREF cor ){
		HBRUSH b = CreateSolidBrush( cor );
		FillRect( dc, &r, b );
		DeleteObject( b );
	}

	void Moldura( HDC dc, RECT r, COLORREF cor, int esp = 1 ){
		for( int i = 0; i < esp; i++ ){
			RECT a = { r.left + i, r.top + i, r.right - i, r.bottom - i };
			HBRUSH b = CreateSolidBrush( cor );
			FrameRect( dc, &a, b );
			DeleteObject( b );
		}
	}

	void Degrade( HDC dc, RECT r, COLORREF a, COLORREF b, bool horizontal ){
		TRIVERTEX v[2] = {
			{ r.left, r.top, (COLOR16)( GetRValue( a ) << 8 ), (COLOR16)( GetGValue( a ) << 8 ), (COLOR16)( GetBValue( a ) << 8 ), 0xFF00 },
			{ r.right, r.bottom, (COLOR16)( GetRValue( b ) << 8 ), (COLOR16)( GetGValue( b ) << 8 ), (COLOR16)( GetBValue( b ) << 8 ), 0xFF00 } };
		GRADIENT_RECT g = { 0, 1 };
		GradientFill( dc, v, 2, &g, 1, horizontal ? GRADIENT_FILL_RECT_H : GRADIENT_FILL_RECT_V );
	}

	void Escrever( HDC dc, HFONT f, COLORREF cor, const std::wstring& s, RECT r, UINT fmt = DT_LEFT | DT_TOP | DT_SINGLELINE ){
		HGDIOBJ old = SelectObject( dc, f );
		SetTextColor( dc, cor );
		SetBkMode( dc, TRANSPARENT );
		DrawTextW( dc, s.c_str(), (int)s.size(), &r, fmt | DT_NOPREFIX );
		SelectObject( dc, old );
	}

	RECT Ret( int x, int y, int w, int h ){ return RECT{ x, y, x + w, y + h }; }

	// janela no estilo do site: fundo areia, borda clara e sombra suave
	void Janela( HDC dc, RECT r ){
		{
			Gdiplus::Graphics g( dc );
			Gdiplus::SolidBrush sombra( Gdiplus::Color( 50, 0, 0, 0 ) );
			g.FillRectangle( &sombra, (int)r.left + 2, (int)r.top + 4, (int)( r.right - r.left ), (int)( r.bottom - r.top ) );
		}
		Retangulo( dc, r, PAINEL );
		Moldura( dc, r, BORDA );
	}

	void Pintar( HDC dc ){
		RECT tudo = { 0, 0, W, H };
		Retangulo( dc, tudo, FUNDO );
		{
			// fundo: a Ilha do Nexus com o mesmo véu suave do site
			Gdiplus::Graphics g( dc );
			if( g_fundo ){
				g.SetInterpolationMode( Gdiplus::InterpolationModeHighQualityBicubic );
				g.DrawImage( g_fundo, 0, 0, W, H );
			}
			Gdiplus::LinearGradientBrush veu( Gdiplus::Point( 0, 0 ), Gdiplus::Point( 0, H ), Gdiplus::Color( 26, 16, 22, 34 ), Gdiplus::Color( 56, 16, 22, 34 ) );
			g.FillRectangle( &veu, 0, 0, W, H );
		}
		// cabeçalho
		RECT topo = Ret( 20, 18, W - 40, 100 );
		Janela( dc, topo );
		if( g_logo ){
			Gdiplus::Graphics g( dc );
			g.SetInterpolationMode( Gdiplus::InterpolationModeHighQualityBicubic );
			int lh = 88, lw = (int)( lh * (double)g_logo->GetWidth() / g_logo->GetHeight() );
			g.DrawImage( g_logo, 32, 24, lw, lh );
		}
		{
			// "NEXUS" em grafite e "RO" em azul, como no site
			HGDIOBJ old = SelectObject( dc, g_titulo );
			SIZE t;
			GetTextExtentPoint32W( dc, L"NEXUS ", 6, &t );
			SelectObject( dc, old );
			Escrever( dc, g_titulo, TEXTO, L"NEXUS", Ret( 116, 30, 300, 44 ) );
			Escrever( dc, g_titulo, AZUL_ESCURO, L"RO", Ret( 116 + t.cx, 30, 120, 44 ) );
		}
		Escrever( dc, g_sub, APAGADO, L"Aplicador da interface", Ret( 118, 74, 400, 22 ) );
		Escrever( dc, g_rotulo, APAGADO, L"INTERFACE", Ret( W - 224, 44, 186, 16 ), DT_RIGHT | DT_SINGLELINE );
		Escrever( dc, g_texto, AZUL_TEXTO, DataInterface(), Ret( W - 224, 62, 186, 20 ), DT_RIGHT | DT_SINGLELINE );

		// painel principal
		RECT p = Ret( 20, 134, W - 40, 262 );
		Janela( dc, p );
		Escrever( dc, g_rotulo, APAGADO, L"1   EXECUTÁVEL HEXED  ·  GERADO PELO WARP", Ret( 40, 152, 600, 18 ) );
		RECT campo = Ret( 40, 176, 506, 36 );
		Retangulo( dc, campo, CAMPO );
		Moldura( dc, campo, GetFocus() == g_entrada ? AZUL : BORDA );
		Escrever( dc, g_texto, TEXTO_2,
			L"É o executável que o WARP gera depois de aplicar os patches (o \"diffado\"). Também aceita um NexusRO.exe que "
			L"já recebeu a interface: ele é refeito com as alterações marcadas. Dá para arrastar o arquivo para cá.",
			Ret( 40, 220, W - 80, 70 ), DT_LEFT | DT_TOP | DT_WORDBREAK );
		Retangulo( dc, Ret( 40, 296, W - 80, 1 ), LINHA );
		Escrever( dc, g_rotulo, APAGADO, L"2   DESTINO", Ret( 40, 308, 600, 18 ) );
		Escrever( dc, g_texto, TEXTO, L"Aplicados\\<data e hora>\\   →   NexusRO.exe   (imagens: direto na nexus_custom.grf)", Ret( 40, 330, W - 80, 20 ) );
		Escrever( dc, g_texto, TEXTO_2, L"Depois, copie o conteúdo da pasta gerada para a pasta do cliente, substituindo os arquivos.",
			Ret( 40, 356, W - 80, 20 ) );

		// alterações
		RECT pa = Ret( 20, 410, W - 40, 364 );
		Janela( dc, pa );
		Escrever( dc, g_rotulo, APAGADO, L"3   ALTERAÇÕES QUE SERÃO APLICADAS", Ret( 40, 428, 600, 18 ) );
		Escrever( dc, g_texto, APAGADO, L"Criação, chave e postura de combate dependem da seleção de personagem.",
			Ret( 40, 746, W - 80, 20 ) );

		// registro
		RECT pr = Ret( 20, Y_REGISTRO, W - 40, 118 );
		Janela( dc, pr );
		Escrever( dc, g_rotulo, APAGADO, L"REGISTRO", Ret( 36, Y_REGISTRO + 8, 200, 18 ) );
		RECT lg = Ret( 32, Y_REGISTRO + 28, W - 64, 80 );
		Retangulo( dc, lg, CAMPO );
		Moldura( dc, lg, BORDA );
		// assinatura numa etiqueta clara, legível sobre a imagem
		RECT et = Ret( W - 132, H - 44, 112, 26 );
		Retangulo( dc, et, TOPO );
		Moldura( dc, et, BORDA );
		Escrever( dc, g_texto, APAGADO, L"© NexusRO", et, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
	}

	void DesenharBotao( const DRAWITEMSTRUCT* d ){
		HDC dc = d->hDC;
		RECT r = d->rcItem;
		int id = (int)d->CtlID;
		bool hover = g_hover == id, apertado = ( d->itemState & ODS_SELECTED ) != 0, ativo = !( d->itemState & ODS_DISABLED );
		if( id >= ID_OPCAO && id < ID_OPCAO + N_OPCOES ){
			int i = id - ID_OPCAO;
			bool on = OpcaoAtiva( i ), marcada = g_opcoes[i].marcada && on;
			Retangulo( dc, r, hover && on ? PASSAR : PAINEL );
			RECT cx = Ret( r.left + 8, r.top + 10, 20, 20 );
			Retangulo( dc, cx, marcada ? AZUL_ESCURO : CAMPO );
			Moldura( dc, cx, !on ? LINHA : ( marcada ? AZUL_FUNDO : ( hover ? AZUL : BORDA ) ) );
			if( marcada ) Escrever( dc, g_botao, BRANCO, L"✓", cx, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
			Escrever( dc, g_botao, on ? TEXTO : DESLIGADO, g_opcoes[i].nome,
				Ret( r.left + 38, r.top + 2, r.right - r.left - 40, 20 ) );
			Escrever( dc, g_texto, on ? APAGADO : DESLIGADO, g_opcoes[i].desc,
				Ret( r.left + 38, r.top + 21, r.right - r.left - 40, 18 ) );
			return;
		}
		wchar_t txt[128];
		GetWindowTextW( d->hwndItem, txt, 128 );
		if( id == ID_APLICAR ){
			// botão principal: azul do tema com texto branco em Cinzel, como "JOGAR" no site
			RECT b = r;
			if( apertado ) OffsetRect( &b, 0, 1 );
			Retangulo( dc, r, AZUL_FUNDO );
			Retangulo( dc, b, ativo ? ( hover ? RGB( 74, 104, 163 ) : AZUL_ESCURO ) : DESLIGADO );
			Moldura( dc, b, AZUL_FUNDO );
			Escrever( dc, g_botaoGrande, BRANCO, txt, b, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}else{
			Retangulo( dc, r, hover ? PASSAR : CAMPO );
			Moldura( dc, r, hover ? AZUL : BORDA );
			Escrever( dc, g_botao, AZUL_TEXTO, txt, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE );
		}
	}

	LRESULT CALLBACK BotaoProc( HWND h, UINT m, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR ){
		if( m == WM_MOUSEMOVE ){
			int id = GetDlgCtrlID( h );
			if( g_hover != id ){
				g_hover = id;
				InvalidateRect( h, nullptr, FALSE );
				TRACKMOUSEEVENT t = { sizeof( t ), TME_LEAVE, h, 0 };
				TrackMouseEvent( &t );
			}
		}else if( m == WM_MOUSELEAVE ){
			g_hover = 0;
			InvalidateRect( h, nullptr, FALSE );
		}else if( m == WM_SETCURSOR ){
			SetCursor( LoadCursor( nullptr, IDC_HAND ) );
			return TRUE;
		}
		return DefSubclassProc( h, m, wp, lp );
	}

	std::wstring EscolherArquivo( HWND dono, const std::wstring& inicial ){
		wchar_t arq[MAX_PATH] = {};
		wcsncpy_s( arq, inicial.c_str(), _TRUNCATE );
		OPENFILENAMEW of = { sizeof( of ) };
		of.hwndOwner = dono;
		of.lpstrFilter = L"Executável (*.exe)\0*.exe\0Todos os arquivos\0*.*\0";
		of.lpstrFile = arq;
		of.nMaxFile = MAX_PATH;
		of.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
		of.lpstrTitle = L"Executável hexed (gerado pelo WARP)";
		return GetOpenFileNameW( &of ) ? arq : L"";
	}

	HWND Controle( const wchar_t* cls, const wchar_t* txt, DWORD estilo, RECT r, int id, HFONT f ){
		HWND c = CreateWindowExW( 0, cls, txt, WS_CHILD | WS_VISIBLE | estilo, r.left, r.top, r.right - r.left, r.bottom - r.top,
			g_wnd, (HMENU)(INT_PTR)id, nullptr, nullptr );
		SendMessageW( c, WM_SETFONT, (WPARAM)f, TRUE );
		if( lstrcmpW( cls, L"BUTTON" ) == 0 ) SetWindowSubclass( c, BotaoProc, 1, 0 );
		return c;
	}

	// marcações lembradas entre usos (aplicador.ini ao lado do programa)
	void SalvarOpcoes(){
		std::wstring ini = PastaDoApp() + L"aplicador.ini";
		for( const Opcao& o : g_opcoes ){
			WritePrivateProfileStringW( L"alteracoes", std::to_wstring( o.bit ).c_str(), o.marcada ? L"1" : L"0", ini.c_str() );
		}
	}

	void CarregarOpcoes(){
		std::wstring ini = PastaDoApp() + L"aplicador.ini";
		for( Opcao& o : g_opcoes ){
			o.marcada = GetPrivateProfileIntW( L"alteracoes", std::to_wstring( o.bit ).c_str(), 1, ini.c_str() ) != 0;
		}
	}

	void Aplicar(){
		std::wstring e = Texto( g_entrada );
		if( e.empty() ){
			MessageBoxW( g_wnd, L"Escolha o executável hexed (gerado pelo WARP).", L"NexusRO", MB_ICONWARNING );
			return;
		}
		SetWindowTextW( g_log, L"" );
		EnableWindow( g_aplicar, FALSE );
		HCURSOR old = SetCursor( LoadCursor( nullptr, IDC_WAIT ) );
		std::wstring pasta;
		bool ok = Executar( e, true, Alteracoes(), pasta, &LogJanela );
		SetCursor( old );
		EnableWindow( g_aplicar, TRUE );
		if( ok ){
			g_ultimaPasta = pasta;
			if( MessageBoxW( g_wnd, L"Interface aplicada!\n\nOs arquivos estão na pasta Aplicados. Abrir a pasta agora?",
				L"NexusRO", MB_ICONINFORMATION | MB_YESNO ) == IDYES ){
				ShellExecuteW( g_wnd, L"open", pasta.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
			}
		}else{
			MessageBoxW( g_wnd, L"Não foi possível aplicar. Veja o registro na janela.", L"NexusRO", MB_ICONERROR );
		}
	}

	LRESULT CALLBACK Proc( HWND h, UINT m, WPARAM wp, LPARAM lp ){
		switch( m ){
			case WM_CREATE: {
				g_wnd = h;
				g_titulo = Fonte( L"Cinzel", 34, FW_BOLD );
				g_sub = Fonte( L"Inter", 16, FW_NORMAL );
				g_rotulo = Fonte( L"Inter", 12, FW_BOLD );
				g_texto = Fonte( L"Inter", 14, FW_NORMAL );
				g_botao = Fonte( L"Inter", 13, FW_BOLD );
				g_botaoGrande = Fonte( L"Cinzel", 22, FW_BOLD );
				g_mono = Fonte( L"Inter", 13, FW_NORMAL );
				g_brPainel = CreateSolidBrush( CAMPO );
				g_brFundo = CreateSolidBrush( FUNDO );
				g_entrada = Controle( L"EDIT", L"", ES_AUTOHSCROLL, Ret( 50, 185, 486, 20 ), ID_ENTRADA, g_texto );
				g_procurar = Controle( L"BUTTON", L"PROCURAR", BS_OWNERDRAW, Ret( 558, 176, 122, 36 ), ID_PROCURAR, g_botao );
				for( int i = 0; i < N_OPCOES; i++ ){
					int col = i < 8 ? 0 : 1, lin = i % 8; // 8 por coluna (a última linha termina em 784, antes do botão em 786)
					g_opcoes[i].h = Controle( L"BUTTON", g_opcoes[i].nome, BS_OWNERDRAW,
						Ret( 32 + col * 330, 450 + lin * 42, 318, 40 ), ID_OPCAO + i, g_botao );
				}
				g_aplicar = Controle( L"BUTTON", L"APLICAR INTERFACE", BS_OWNERDRAW, Ret( 20, Y_APLICAR, W - 40, 50 ), ID_APLICAR, g_botaoGrande );
				g_log = Controle( L"EDIT", L"", ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL, Ret( 38, Y_REGISTRO + 32, W - 76, 72 ), ID_LOG, g_mono );
				g_abrir = Controle( L"BUTTON", L"ABRIR PASTA APLICADOS", BS_OWNERDRAW, Ret( 20, H - 48, 220, 34 ), ID_ABRIR, g_botao );
				SendMessageW( g_entrada, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM( 2, 2 ) );
				LogJanela( L"Escolha o executável hexed e clique em Aplicar interface.", 0 );
				DragAcceptFiles( h, TRUE );
				return 0;
			}
			case WM_PAINT: {
				PAINTSTRUCT ps;
				HDC dc = BeginPaint( h, &ps );
				// sem tremer: pinta numa imagem e copia
				HDC mem = CreateCompatibleDC( dc );
				HBITMAP bmp = CreateCompatibleBitmap( dc, W, H );
				HGDIOBJ old = SelectObject( mem, bmp );
				Pintar( mem );
				BitBlt( dc, 0, 0, W, H, mem, 0, 0, SRCCOPY );
				SelectObject( mem, old );
				DeleteObject( bmp );
				DeleteDC( mem );
				EndPaint( h, &ps );
				return 0;
			}
			case WM_ERASEBKGND:
				return 1;
			case WM_CTLCOLOREDIT:
			case WM_CTLCOLORSTATIC:
				SetTextColor( (HDC)wp, (HWND)lp == g_log ? TEXTO_2 : TEXTO );
				SetBkColor( (HDC)wp, CAMPO );
				return (LRESULT)g_brPainel;
			case WM_DRAWITEM:
				DesenharBotao( reinterpret_cast<const DRAWITEMSTRUCT*>( lp ) );
				return TRUE;
			case WM_DROPFILES: {
				wchar_t arq[MAX_PATH];
				DragQueryFileW( (HDROP)wp, 0, arq, MAX_PATH );
				DragFinish( (HDROP)wp );
				SetWindowTextW( g_entrada, arq );
				return 0;
			}
			case WM_COMMAND:
				if( HIWORD( wp ) == EN_SETFOCUS || HIWORD( wp ) == EN_KILLFOCUS ){
					RECT c = Ret( 40, 176, 506, 36 );
					InvalidateRect( h, &c, FALSE );
				}
				switch( LOWORD( wp ) ){
					case ID_PROCURAR: {
						std::wstring a = EscolherArquivo( h, Texto( g_entrada ) );
						if( !a.empty() ) SetWindowTextW( g_entrada, a.c_str() );
						return 0;
					}
					case ID_APLICAR:
						Aplicar();
						return 0;
					default:
						if( LOWORD( wp ) >= ID_OPCAO && LOWORD( wp ) < ID_OPCAO + N_OPCOES ){
							int i = LOWORD( wp ) - ID_OPCAO;
							if( OpcaoAtiva( i ) ){
								g_opcoes[i].marcada = !g_opcoes[i].marcada;
								SalvarOpcoes();
								for( const Opcao& o : g_opcoes ) InvalidateRect( o.h, nullptr, FALSE );
							}
							return 0;
						}
						break;
					case ID_ABRIR:
						CreateDirectoryW( PastaAplicados().c_str(), nullptr );
						ShellExecuteW( h, L"open", ( g_ultimaPasta.empty() ? PastaAplicados() : g_ultimaPasta ).c_str(), nullptr, nullptr, SW_SHOWNORMAL );
						return 0;
				}
				break;
			case WM_DESTROY:
				PostQuitMessage( 0 );
				return 0;
		}
		return DefWindowProcW( h, m, wp, lp );
	}

	// Linha de comando: "Aplicador NexusRO.exe" <hexed.exe> [/semgrf]  ->  Aplicados\<data>\ (registro em aplicador.log)
	FILE* g_arqLog = nullptr;
	void LogArquivo( const std::wstring& s, int tipo ){
		const wchar_t* pre[] = { L"", L"AVISO: ", L"ERRO: ", L"" };
		if( g_arqLog ){ fwprintf( g_arqLog, L"%s%s\n", pre[tipo], s.c_str() ); fflush( g_arqLog ); }
	}

	void CarregarFontes(){
		const int ids[] = { IDR_FONTE_TITULO, IDR_FONTE_TEXTO };
		for( int id : ids ){
			const unsigned char* p;
			DWORD n, qtd = 0;
			if( Recurso( id, p, n ) ) AddFontMemResourceEx( (void*)p, n, nullptr, &qtd );
		}
	}

	Gdiplus::Image* CarregarImagem( int id ){
		const unsigned char* p;
		DWORD n;
		if( !Recurso( id, p, n ) ) return nullptr;
		IStream* s = SHCreateMemStream( p, n );
		if( !s ) return nullptr;
		Gdiplus::Image* img = Gdiplus::Image::FromStream( s );
		s->Release();
		return img;
	}
}

int WINAPI wWinMain( HINSTANCE inst, HINSTANCE, LPWSTR, int show ){
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW( GetCommandLineW(), &argc );
	if( argc >= 2 ){
		bool grf = true;
		unsigned alt = embutir::TODAS;
		for( int i = 2; i < argc; i++ ){
			if( _wcsicmp( argv[i], L"/semgrf" ) == 0 ) grf = false;
			if( _wcsnicmp( argv[i], L"/alteracoes=", 12 ) == 0 ){
				// ex.: /alteracoes=login,selecao,criacao,chave,combate,fade,status,item,equip,inventario,habilidades,menu,quests,pokedex,lgp
				std::wstring v = argv[i] + 12;
				alt = 0;
				const wchar_t* nomes[] = { L"login", L"selecao", L"criacao", L"chave", L"combate", L"fade", L"status", L"item", L"", L"equip", L"inventario", L"habilidades", L"menu", L"quests", L"pokedex", L"lgp" };
				for( int k = 0; k < 16; k++ ) if( nomes[k][0] ) if( v.find( nomes[k] ) != std::wstring::npos ) alt |= 1u << k;
			}
		}
		_wfopen_s( &g_arqLog, ( PastaDoApp() + L"aplicador.log" ).c_str(), L"w, ccs=UTF-8" );
		std::wstring pasta;
		if( !( alt & embutir::SELECAO ) ) alt &= ~( embutir::CRIACAO | embutir::CHAVE | embutir::COMBATE );
		bool ok = Executar( argv[1], grf, alt, pasta, &LogArquivo );
		if( g_arqLog ) fclose( g_arqLog );
		return ok ? 0 : 1;
	}

	Gdiplus::GdiplusStartupInput gsi;
	ULONG_PTR token;
	Gdiplus::GdiplusStartup( &token, &gsi, nullptr );
	CarregarFontes();
	CarregarOpcoes();
	g_logo = CarregarImagem( IDR_LOGO );
	g_fundo = CarregarImagem( IDR_FUNDO );
	INITCOMMONCONTROLSEX icc = { sizeof( icc ), ICC_STANDARD_CLASSES };
	InitCommonControlsEx( &icc );

	WNDCLASSEXW wc = { sizeof( wc ) };
	wc.lpfnWndProc = Proc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursor( nullptr, IDC_ARROW );
	wc.lpszClassName = L"AplicadorNexusRO";
	wc.hIcon = LoadIconW( inst, MAKEINTRESOURCEW( IDI_APP ) );
	wc.hIconSm = wc.hIcon;
	RegisterClassExW( &wc );
	DWORD estilo = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT r = { 0, 0, W, H };
	AdjustWindowRect( &r, estilo, FALSE );
	HWND w = CreateWindowExW( 0, wc.lpszClassName, L"NexusRO · Aplicador da interface", estilo,
		CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr );
	// barra de título clara, na cor do cabeçalho do site (Windows 10/11)
	BOOL escuro = FALSE;
	HMODULE dwm = LoadLibraryW( L"dwmapi.dll" );
	if( dwm ){
		auto f = reinterpret_cast<HRESULT( WINAPI* )( HWND, DWORD, LPCVOID, DWORD )>( GetProcAddress( dwm, "DwmSetWindowAttribute" ) );
		if( f ){
			f( w, 20, &escuro, sizeof( escuro ) );
			COLORREF cap = TOPO, txt = TEXTO;
			f( w, 35, &cap, sizeof( cap ) );
			f( w, 36, &txt, sizeof( txt ) );
		}
	}
	ShowWindow( w, show );
	MSG m;
	while( GetMessageW( &m, nullptr, 0, 0 ) ){
		if( !IsDialogMessageW( w, &m ) ){
			TranslateMessage( &m );
			DispatchMessageW( &m );
		}
	}
	delete g_logo;
	delete g_fundo;
	Gdiplus::GdiplusShutdown( token );
	return 0;
}

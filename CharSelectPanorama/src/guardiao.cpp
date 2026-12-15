// Shim do Guardião no framework: o módulo de verdade é o guardiao.dll (pasta do NexusRO.exe, projeto ..\..\Guardiao).
// Sem o guardiao.dll o jogo não abre (como no Gepard). O framework só empresta serviços (log, char.grf, SendPacket).
#include "guardiao.hpp"
#include <string>
#include <vector>
#include "game.hpp"
#include "log.hpp"
#include "vfs.hpp"

namespace {
	struct GuardiaoHost {
		uint32_t versao;
		void ( *Log )( const char* );
		bool ( *LerRecurso )( const wchar_t*, void*, void ( * )( void*, const unsigned char*, size_t ) );
		int ( *TamanhoPacote )( uint16_t );
		bool ( *EnviarPacote )( const void*, int );
	};
	constexpr uint32_t HOST_VERSAO = 1;

	struct Api {
		int ( *Iniciar )( const GuardiaoHost* ) = nullptr;
		int ( *FiltrarRecv )( uintptr_t, char*, int, int ) = nullptr;
		int ( *Retido )( uintptr_t ) = nullptr;
		int ( *EntregarPendente )( uintptr_t, char*, int ) = nullptr;
		void ( *OnConexao )( uintptr_t, int ) = nullptr;
		void ( *Poll )() = nullptr;
		void ( *PermitirDestino )( uint32_t, uint16_t ) = nullptr;
		void ( *OnPacket )( uint16_t, const uint8_t*, size_t ) = nullptr;
		void ( *VerificarDestino )( const void*, int ) = nullptr;
		int ( *EmbrulharEnvio )( int, const void*, uint8_t*, size_t, int* ) = nullptr;
		void ( *ContarEnvio )( int ) = nullptr;
	} g_api;
	bool g_ativo = false;

	void HLog( const char* l ){ logger::Write( "%s", l ); }
	bool HLer( const wchar_t* nome, void* ctx, void ( *acrescentar )( void*, const unsigned char*, size_t ) ){
		std::vector<unsigned char> d;
		if( !vfs::Read( nome, d ) ) return false;
		acrescentar( ctx, d.data(), d.size() );
		return true;
	}
	int HTam( uint16_t id ){ return game::PacketLen( id ); }
	bool HEnviar( const void* b, int n ){ return game::SendPacket( b, n ); }
	const GuardiaoHost g_host = { HOST_VERSAO, &HLog, &HLer, &HTam, &HEnviar };

	[[noreturn]] void Falha( const wchar_t* motivo ){
		logger::Write( "Guardiao: %ls", motivo );
		MessageBoxW( nullptr, motivo, L"Guardião", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND );
		TerminateProcess( GetCurrentProcess(), 1 );
		for( ;; ) Sleep( 1000 );
	}
	template <class F> bool Achar( HMODULE m, const char* nome, F& f ){
		f = reinterpret_cast<F>( GetProcAddress( m, nome ) );
		return f != nullptr;
	}
}

bool guardiao::Install( HINSTANCE ){
	wchar_t p[MAX_PATH];
	GetModuleFileNameW( nullptr, p, MAX_PATH );
	std::wstring dll = p;
	dll.erase( dll.find_last_of( L'\\' ) + 1 );
	dll += L"guardiao.dll";
	HMODULE m = LoadLibraryW( dll.c_str() );
	if( m == nullptr ) Falha( L"guardiao.dll não encontrado ou inválido.\nReinstale o cliente do jogo." );
	bool ok = Achar( m, "Guardiao_Iniciar", g_api.Iniciar ) & Achar( m, "Guardiao_FiltrarRecv", g_api.FiltrarRecv )
		& Achar( m, "Guardiao_Retido", g_api.Retido ) & Achar( m, "Guardiao_EntregarPendente", g_api.EntregarPendente )
		& Achar( m, "Guardiao_OnConexao", g_api.OnConexao ) & Achar( m, "Guardiao_Poll", g_api.Poll )
		& Achar( m, "Guardiao_PermitirDestino", g_api.PermitirDestino ) & Achar( m, "Guardiao_OnPacket", g_api.OnPacket )
		& Achar( m, "Guardiao_VerificarDestino", g_api.VerificarDestino ) & Achar( m, "Guardiao_EmbrulharEnvio", g_api.EmbrulharEnvio )
		& Achar( m, "Guardiao_ContarEnvio", g_api.ContarEnvio );
	if( !ok ) Falha( L"guardiao.dll de versão incompatível.\nReinstale o cliente do jogo." );
	if( !g_api.Iniciar( &g_host ) ) Falha( L"guardiao.dll sem chave configurada ou incompatível com este cliente." );
	g_ativo = true;
	return true;
}

bool guardiao::Ativo(){ return g_ativo; }
int guardiao::FiltrarRecv( uintptr_t s, char* buf, int r, int cap ){ return g_ativo ? g_api.FiltrarRecv( s, buf, r, cap ) : r; }
int guardiao::Retido( uintptr_t s ){ return g_ativo ? g_api.Retido( s ) : 0; }
int guardiao::EntregarPendente( uintptr_t s, char* buf, int cap ){ return g_ativo ? g_api.EntregarPendente( s, buf, cap ) : 0; }
void guardiao::OnConexao( uintptr_t s, bool nova ){ if( g_ativo ) g_api.OnConexao( s, nova ? 1 : 0 ); }
void guardiao::Poll(){ if( g_ativo ) g_api.Poll(); }
void guardiao::PermitirDestino( uint32_t ip, uint16_t porta ){ if( g_ativo ) g_api.PermitirDestino( ip, porta ); }
void guardiao::OnPacket( uint16_t id, const uint8_t* d, size_t n ){ if( g_ativo ) g_api.OnPacket( id, d, n ); }
void guardiao::VerificarDestino( const void* sa, int len ){ if( g_ativo ) g_api.VerificarDestino( sa, len ); }
bool guardiao::EmbrulharEnvio( int len, const void* buf, uint8_t* saida, size_t cap, int& len_saida ){
	if( !g_ativo ) return false;
	int n = 0;
	bool ok = g_api.EmbrulharEnvio( len, buf, saida, cap, &n ) != 0;
	if( ok ) len_saida = n;
	return ok;
}
void guardiao::ContarEnvio( int len ){ if( g_ativo ) g_api.ContarEnvio( len ); }

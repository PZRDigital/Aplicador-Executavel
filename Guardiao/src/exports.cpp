// Pontos de entrada do guardiao.dll (chamados pelo shim em NexusRO.exe).
#include "host.hpp"
#include "guardiao.hpp"
#include <cstdarg>
#include <cstdio>

const GuardiaoHost* g_host = nullptr;
static HINSTANCE g_self = nullptr;

void logger::Write( const char* fmt, ... ){
	char b[512];
	va_list a;
	va_start( a, fmt );
	vsnprintf( b, sizeof( b ), fmt, a );
	va_end( a );
	if( g_host && g_host->Log ) g_host->Log( b );
}
int game::PacketLen( uint16_t id ){ return g_host && g_host->TamanhoPacote ? g_host->TamanhoPacote( id ) : 0; }
bool game::SendPacket( const void* buf, int len ){ return g_host && g_host->EnviarPacote && g_host->EnviarPacote( buf, len ); }
static void Acrescentar( void* ctx, const unsigned char* p, size_t n ){ static_cast<std::vector<unsigned char>*>( ctx )->insert( static_cast<std::vector<unsigned char>*>( ctx )->end(), p, p + n ); }
bool vfs::Read( const std::wstring& path, std::vector<unsigned char>& out ){
	return g_host && g_host->LerRecurso && g_host->LerRecurso( path.c_str(), &out, &Acrescentar );
}

BOOL WINAPI DllMain( HINSTANCE h, DWORD motivo, LPVOID ){
	if( motivo == DLL_PROCESS_ATTACH ){ g_self = h; DisableThreadLibraryCalls( h ); }
	return TRUE;
}

#define EXPORTA extern "C" __declspec( dllexport )
EXPORTA int Guardiao_Iniciar( const GuardiaoHost* host ){
	if( host == nullptr || host->versao != GUARDIAO_HOST_VERSAO ) return 0;
	g_host = host;
	return guardiao::Install( g_self ) ? 1 : 0;
}
EXPORTA int Guardiao_Ativo(){ return guardiao::Ativo() ? 1 : 0; }
EXPORTA int Guardiao_FiltrarRecv( uintptr_t s, char* buf, int r, int cap ){ return guardiao::FiltrarRecv( s, buf, r, cap ); }
EXPORTA int Guardiao_Retido( uintptr_t s ){ return guardiao::Retido( s ); }
EXPORTA int Guardiao_EntregarPendente( uintptr_t s, char* buf, int cap ){ return guardiao::EntregarPendente( s, buf, cap ); }
EXPORTA void Guardiao_OnConexao( uintptr_t s, int nova ){ guardiao::OnConexao( s, nova != 0 ); }
EXPORTA void Guardiao_Poll(){ guardiao::Poll(); }
EXPORTA void Guardiao_PermitirDestino( uint32_t ip, uint16_t porta ){ guardiao::PermitirDestino( ip, porta ); }
EXPORTA void Guardiao_OnPacket( uint16_t id, const uint8_t* d, size_t n ){ guardiao::OnPacket( id, d, n ); }
EXPORTA void Guardiao_VerificarDestino( const void* sa, int len ){ guardiao::VerificarDestino( sa, len ); }
EXPORTA int Guardiao_EmbrulharEnvio( int len, const void* buf, uint8_t* saida, size_t cap, int* len_saida ){
	int n = 0;
	bool ok = guardiao::EmbrulharEnvio( len, buf, saida, cap, n );
	*len_saida = n;
	return ok ? 1 : 0;
}
EXPORTA void Guardiao_ContarEnvio( int len ){ guardiao::ContarEnvio( len ); }

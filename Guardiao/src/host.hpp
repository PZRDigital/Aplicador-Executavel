#pragma once
// Serviços que o framework (NexusRO.exe) empresta ao guardiao.dll.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>

struct GuardiaoHost {
	uint32_t versao;                                   // GUARDIAO_HOST_VERSAO
	void ( *Log )( const char* linha );
	// lê um arquivo da interface (char.grf / charselect\); acrescenta os bytes via "acrescentar"
	bool ( *LerRecurso )( const wchar_t* nome, void* ctx, void ( *acrescentar )( void*, const unsigned char*, size_t ) );
	int ( *TamanhoPacote )( uint16_t id );             // tabela de pacotes do cliente (-1 = variável, 0 = desconhecido)
	bool ( *EnviarPacote )( const void* buf, int len ); // SendPacket do cliente
};
constexpr uint32_t GUARDIAO_HOST_VERSAO = 1;

extern const GuardiaoHost* g_host;
namespace logger { void Write( const char* fmt, ... ); }
namespace game { int PacketLen( uint16_t id ); bool SendPacket( const void* buf, int len ); }
namespace vfs { bool Read( const std::wstring& path, std::vector<unsigned char>& out ); }

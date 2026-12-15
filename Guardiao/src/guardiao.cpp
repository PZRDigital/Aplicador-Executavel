// Guardião: proteção do cliente NexusRO. Ver guardiao.hpp e Emulador/src/common/guardiao.hpp.
#include "guardiao.hpp"

#include <winsock2.h>
#include <windows.h>
#include <intrin.h>
#include <tlhelp32.h>
#include <wincrypt.h>
#include <wincodec.h>
#pragma comment( lib, "advapi32.lib" )
#pragma comment( lib, "windowscodecs.lib" )
#pragma comment( lib, "ole32.lib" )

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "host.hpp"
#include "miniz.h"

namespace {
	// ------------------------------------------------------------------ protocolo
	constexpr uint16_t PKT_LOGIN_DESAFIO = 0x0C40;
	constexpr uint16_t PKT_LOGIN_PROVA = 0x0C41;
	constexpr uint16_t PKT_MAP_DESAFIO = 0x0C42;
	constexpr uint16_t PKT_MAP_PULSO = 0x0C43;
	constexpr uint16_t PKT_MAP_OCORRENCIA = 0x0C44;
	constexpr uint16_t PKT_BLOQUEIO = 0x0C45;   // computador banido: expira.L (unix; 0 = permanente)
	constexpr uint16_t PKT_MAP_ARQUIVOS = 0x0C46; // resumo dos arquivos do jogo
	constexpr uint16_t PKT_ARQ_PEDIDO = 0x0C47;   // servidor: o resumo divergiu, mande a parte "proxima" dos detalhes
	constexpr uint16_t PKT_MAP_ARQ_PARTE = 0x0C48; // detalhes dos arquivos, uma parte por vez
	constexpr uint16_t PKT_CIFRA_ENTRADA = 0x0C50; // pacote do jogo cifrado, cliente -> servidor
	constexpr uint16_t PKT_CIFRA_SAIDA = 0x0C51;   // idem, servidor -> cliente
	constexpr uint32_t FLAG_CIFRA = 0x80000000u;   // bit 31 das flags do pulso: "daqui em diante vou cifrar"
	constexpr size_t DETALHE = 64;
	constexpr DWORD PULSO_MS = 10000;

	enum Codigo : uint32_t {
		COD_DEPURADOR = 1, COD_TRAPACA = 2, COD_AUTOMACAO = 3, COD_ANALISE = 4,
		COD_CODIGO = 5, COD_DLL = 6, COD_VIRTUAL = 7, COD_MEMORIA = 8, COD_ENTRADA = 9,
		COD_DESTINO = 10, COD_AMBIENTE = 11,
		COD_SPRITE = 12, COD_DRIVER = 13, COD_GRF = 14, COD_VERSAO = 15,
		COD_INFO_VERSAO = 16, // informativo: o servidor compara com versao_minima (não entra nas flags do pulso)
		COD_THOR = 17,        // thorsecurity.dll ausente do processo (o servidor só dá valor com exigir_thor: 1)
	};
	constexpr const char* GUARDIAO_VERSAO = "1.4.0";

	// Chave gravada pelo Aplicador NexusRO / tools/embutir.py (não mudar o formato)
#pragma pack( push, 1 )
	struct ChaveGuardiao {
		char magic[12];
		uint8_t chave[32];
	};
#pragma pack( pop )
	volatile ChaveGuardiao g_chave = { { 'C', 'O', 'D', 'E', 'X', '_', 'G', 'U', 'A', 'R', 'D', '1' }, {} };

	// ------------------------------------------------------------------ SHA-256 / HMAC
	struct Sha256 {
		uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
		uint8_t buf[64] = {};
		uint64_t total = 0;
		size_t used = 0;

		static uint32_t Ror( uint32_t x, int n ){ return ( x >> n ) | ( x << ( 32 - n ) ); }
		void Bloco( const uint8_t* p ){
			static const uint32_t k[64] = {
				0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
				0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
				0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
				0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
				0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
				0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
				0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
				0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
			uint32_t w[64];
			for( int i = 0; i < 16; i++ ) w[i] = ( (uint32_t)p[i * 4] << 24 ) | ( (uint32_t)p[i * 4 + 1] << 16 ) | ( (uint32_t)p[i * 4 + 2] << 8 ) | p[i * 4 + 3];
			for( int i = 16; i < 64; i++ ){
				uint32_t s0 = Ror( w[i - 15], 7 ) ^ Ror( w[i - 15], 18 ) ^ ( w[i - 15] >> 3 );
				uint32_t s1 = Ror( w[i - 2], 17 ) ^ Ror( w[i - 2], 19 ) ^ ( w[i - 2] >> 10 );
				w[i] = w[i - 16] + s0 + w[i - 7] + s1;
			}
			uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
			for( int i = 0; i < 64; i++ ){
				uint32_t t1 = hh + ( Ror( e, 6 ) ^ Ror( e, 11 ) ^ Ror( e, 25 ) ) + ( ( e & f ) ^ ( ~e & g ) ) + k[i] + w[i];
				uint32_t t2 = ( Ror( a, 2 ) ^ Ror( a, 13 ) ^ Ror( a, 22 ) ) + ( ( a & b ) ^ ( a & c ) ^ ( b & c ) );
				hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
			}
			h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
		}
		void Add( const void* data, size_t n ){
			const uint8_t* p = static_cast<const uint8_t*>( data );
			total += n;
			while( n > 0 ){
				size_t take = 64 - used < n ? 64 - used : n;
				memcpy( buf + used, p, take );
				used += take; p += take; n -= take;
				if( used == 64 ){ Bloco( buf ); used = 0; }
			}
		}
		void AddU32( uint32_t v ){ Add( &v, 4 ); } // x86: little-endian, igual ao servidor
		void End( uint8_t out[32] ){
			uint64_t bits = total * 8;
			uint8_t pad = 0x80, zero = 0;
			Add( &pad, 1 );
			while( used != 56 ) Add( &zero, 1 );
			uint8_t len[8];
			for( int i = 0; i < 8; i++ ) len[i] = (uint8_t)( bits >> ( 56 - i * 8 ) );
			Add( len, 8 );
			for( int i = 0; i < 8; i++ ){
				out[i * 4] = (uint8_t)( h[i] >> 24 ); out[i * 4 + 1] = (uint8_t)( h[i] >> 16 );
				out[i * 4 + 2] = (uint8_t)( h[i] >> 8 ); out[i * 4 + 3] = (uint8_t)h[i];
			}
		}
	};

	// A chave gravada pelo Aplicador fica mascarada no executável (XOR com SHA-256("GUARD-MASK-v1" + marcador)): não
	// aparece como 32 bytes soltos depois do marcador. A mesma máscara está em tools/embutir.py e fonte/embutir.cpp.
	const uint8_t* MascaraChave(){
		static uint8_t m[32];
		static const bool pronta = [](){
			char marca[12];
			for( int i = 0; i < 12; i++ ) marca[i] = g_chave.magic[i];
			Sha256 s;
			s.Add( "GUARD-MASK-v1", 13 );
			s.Add( marca, 12 );
			s.End( m );
			return true;
		}();
		(void)pronta;
		return m;
	}

	struct Hmac {
		Sha256 inner, outer;
		Hmac(){
			uint8_t k[64] = {};
			const uint8_t* mascara = MascaraChave();
			for( int i = 0; i < 32; i++ ) k[i] = g_chave.chave[i] ^ mascara[i];
			uint8_t ipad[64], opad[64];
			for( int i = 0; i < 64; i++ ){ ipad[i] = k[i] ^ 0x36; opad[i] = k[i] ^ 0x5c; }
			SecureZeroMemory( k, sizeof( k ) );
			inner.Add( ipad, 64 );
			outer.Add( opad, 64 );
		}
		void Add( const void* d, size_t n ){ inner.Add( d, n ); }
		void AddU32( uint32_t v ){ inner.AddU32( v ); }
		void End( uint8_t out[32] ){
			uint8_t ih[32];
			inner.End( ih );
			outer.Add( ih, 32 );
			outer.End( out );
		}
	};

	// ChaCha20 (RFC 8439), nonce zero; Xor() cifra/decifra em sequência (igual à do servidor, common/guardiao.hpp)
	struct ChaCha20 {
		uint32_t st[16] = {};
		uint8_t blk[64] = {};
		size_t usado = 64;

		static uint32_t Rol( uint32_t x, int n ){ return ( x << n ) | ( x >> ( 32 - n ) ); }
		static uint32_t Le( const uint8_t* p ){ return (uint32_t)p[0] | ( (uint32_t)p[1] << 8 ) | ( (uint32_t)p[2] << 16 ) | ( (uint32_t)p[3] << 24 ); }
		void Iniciar( const uint8_t chave[32] ){
			static const char* c = "expand 32-byte k";
			for( int i = 0; i < 4; i++ ) st[i] = Le( reinterpret_cast<const uint8_t*>( c ) + i * 4 );
			for( int i = 0; i < 8; i++ ) st[4 + i] = Le( chave + i * 4 );
			st[12] = st[13] = st[14] = st[15] = 0;
			usado = 64;
		}
		void Bloco(){
			uint32_t x[16];
			memcpy( x, st, sizeof( x ) );
			auto qr = [&]( int a, int b, int c, int d ){
				x[a] += x[b]; x[d] ^= x[a]; x[d] = Rol( x[d], 16 );
				x[c] += x[d]; x[b] ^= x[c]; x[b] = Rol( x[b], 12 );
				x[a] += x[b]; x[d] ^= x[a]; x[d] = Rol( x[d], 8 );
				x[c] += x[d]; x[b] ^= x[c]; x[b] = Rol( x[b], 7 );
			};
			for( int i = 0; i < 10; i++ ){
				qr( 0, 4, 8, 12 ); qr( 1, 5, 9, 13 ); qr( 2, 6, 10, 14 ); qr( 3, 7, 11, 15 );
				qr( 0, 5, 10, 15 ); qr( 1, 6, 11, 12 ); qr( 2, 7, 8, 13 ); qr( 3, 4, 9, 14 );
			}
			for( int i = 0; i < 16; i++ ){
				uint32_t v = x[i] + st[i];
				blk[i * 4] = (uint8_t)v; blk[i * 4 + 1] = (uint8_t)( v >> 8 ); blk[i * 4 + 2] = (uint8_t)( v >> 16 ); blk[i * 4 + 3] = (uint8_t)( v >> 24 );
			}
			st[12]++;
			usado = 0;
		}
		void Xor( uint8_t* dados, size_t n ){
			for( size_t i = 0; i < n; i++ ){
				if( usado == 64 ) Bloco();
				dados[i] ^= blk[usado++];
			}
		}
	};

	// Texto ofuscado em tempo de compilação (cada literal com a sua própria chave): as listas de programas e de caminhos
	// não aparecem em claro no executável (strings, editor hexadecimal).
	template <size_t N> struct Ofusc {
		char d[N];
		uint8_t k;
		constexpr Ofusc( const char ( &s )[N], uint8_t chave ) : d{}, k( chave ){ for( size_t i = 0; i < N; i++ ) d[i] = (char)( s[i] ^ (uint8_t)( chave + i * 31 ) ); }
		std::string Claro() const { std::string r( N - 1, '\0' ); for( size_t i = 0; i + 1 < N; i++ ) r[i] = (char)( d[i] ^ (uint8_t)( k + i * 31 ) ); return r; }
	};
	template <size_t N> struct OfuscW {
		wchar_t d[N];
		uint8_t k;
		constexpr OfuscW( const wchar_t ( &s )[N], uint8_t chave ) : d{}, k( chave ){ for( size_t i = 0; i < N; i++ ) d[i] = (wchar_t)( s[i] ^ (wchar_t)(uint8_t)( chave + i * 31 ) ); }
		std::wstring Claro() const { std::wstring r( N - 1, L'\0' ); for( size_t i = 0; i + 1 < N; i++ ) r[i] = (wchar_t)( d[i] ^ (wchar_t)(uint8_t)( k + i * 31 ) ); return r; }
	};
#define GS( lit ) ( []{ constexpr Ofusc<sizeof( lit )> o( lit, (uint8_t)( __COUNTER__ * 53 + 17 ) ); return o.Claro(); }() )
#define GW( lit ) ( []{ constexpr OfuscW<sizeof( lit ) / sizeof( wchar_t )> o( lit, (uint8_t)( __COUNTER__ * 71 + 29 ) ); return o.Claro(); }() )

	// ------------------------------------------------------------------ estado
	std::mutex g_lock;
	bool g_ativo = false;
	uint8_t g_hwid[32] = {};
	bool g_hwidPronto = false;

	uint32_t g_mapNonce = 0;    // desafio do map-server atual (0 = sem sessão no mapa)
	uint32_t g_cnonce = 0;
	uint32_t g_seq = 0;
	DWORD g_ultimoPulso = 0;
	bool g_pulsoPendente = false;                // montado no Poll, na hora do envio
	bool g_pulsoEnviado = false;                 // o primeiro pulso desta conexão já saiu
	// Cifra dos pacotes do mapa (o servidor pede no desafio com `cifrar: 1`). Ativa logo depois do primeiro pulso.
	bool g_cifrarSolicitado = false;
	std::atomic<bool> g_cifraAtiva{ false };
	std::mutex g_criptoLock;
	ChaCha20 g_c2s, g_s2c;
	std::atomic<uint32_t> g_enviados{ 0 };       // bytes que o SendPacket do cliente mandou nesta conexão
	std::atomic<uint32_t> g_flags{ 0 };          // ocorrências ativas (bit = 1 << código)
	std::set<std::string> g_ocorridas;           // código:detalhe já relatados
	std::deque<std::pair<uint32_t, std::string>> g_ocorrenciasPendentes; // relatadas antes do desafio
	std::deque<std::vector<uint8_t>> g_saida;    // pacotes para o SendPacket (thread principal)
	std::deque<std::pair<uint32_t, std::string>> g_ocorrFila; // ocorrências a enviar: seq e assinatura saem na hora do envio

	uint32_t Aleatorio(){
		uint32_t v = 0;
		HCRYPTPROV prov = 0;
		if( CryptAcquireContextW( &prov, nullptr, nullptr, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT ) ){
			CryptGenRandom( prov, sizeof( v ), reinterpret_cast<BYTE*>( &v ) );
			CryptReleaseContext( prov, 0 );
		}
		if( v == 0 ) v = GetTickCount() ^ ( GetCurrentProcessId() << 16 ) ^ 0x9E3779B9u;
		return v ? v : 1;
	}

	void Poe16( std::vector<uint8_t>& p, uint16_t v ){ p.push_back( (uint8_t)v ); p.push_back( (uint8_t)( v >> 8 ) ); }
	void Poe32( std::vector<uint8_t>& p, uint32_t v ){ for( int i = 0; i < 4; i++ ) p.push_back( (uint8_t)( v >> ( i * 8 ) ) ); }
	uint32_t Le32( const uint8_t* p ){ uint32_t v; memcpy( &v, p, 4 ); return v; }
	uint16_t Le16( const uint8_t* p ){ uint16_t v; memcpy( &v, p, 2 ); return v; }

	// ------------------------------------------------------------------ HWID
	bool Generico( const std::string& s ){
		if( s.size() < 4 ) return true;
		static const char* lixo[] = { "to be filled", "default string", "not specified", "system serial", "none", "0123456789", "123456789", "chassis serial", "base board serial", "o.e.m" };
		std::string l;
		for( char c : s ) l.push_back( (char)tolower( (unsigned char)c ) );
		for( const char* x : lixo ) if( l.find( x ) != std::string::npos ) return true;
		bool igual = true;
		for( char c : s ) if( c != s[0] ) igual = false;
		return igual;
	}

	// SMBIOS: UUID do sistema (tipo 1) e série da placa-mãe (tipo 2)
	void LerSmbios( std::string& uuid, std::string& placa ){
		UINT n = GetSystemFirmwareTable( 'RSMB', 0, nullptr, 0 );
		if( n < 8 ) return;
		std::vector<uint8_t> raw( n );
		if( GetSystemFirmwareTable( 'RSMB', 0, raw.data(), n ) != n ) return;
		uint32_t len = Le32( raw.data() + 4 );
		const uint8_t* p = raw.data() + 8;
		const uint8_t* fim = p + ( len < n - 8 ? len : n - 8 );
		while( p + 4 <= fim ){
			uint8_t tipo = p[0], tam = p[1];
			if( tam < 4 || p + tam > fim ) break;
			const char* strs = reinterpret_cast<const char*>( p + tam );
			auto texto = [&]( uint8_t idx ) -> std::string {
				if( idx == 0 ) return "";
				const char* s = strs;
				for( uint8_t i = 1; i < idx && s < (const char*)fim && *s; i++ ) s += strnlen( s, (const char*)fim - s ) + 1;
				return s < (const char*)fim ? std::string( s, strnlen( s, (const char*)fim - s ) ) : "";
			};
			if( tipo == 1 && tam >= 0x19 ){
				const uint8_t* u = p + 8;
				bool zeros = true, ffs = true;
				for( int i = 0; i < 16; i++ ){ zeros &= u[i] == 0; ffs &= u[i] == 0xFF; }
				static const uint8_t padrao[16] = { 0x03, 0x00, 0x02, 0x00, 0x04, 0x00, 0x05, 0x00, 0x00, 0x06, 0x00, 0x07, 0x00, 0x08, 0x00, 0x09 };
				if( !zeros && !ffs && memcmp( u, padrao, 16 ) != 0 ) uuid.assign( reinterpret_cast<const char*>( u ), 16 );
			}else if( tipo == 2 && tam >= 8 ){
				std::string s = texto( p[7] );
				if( !Generico( s ) ) placa = s;
			}else if( tipo == 127 ){
				break;
			}
			// fim das strings: dois zeros seguidos
			const uint8_t* q = p + tam;
			while( q + 1 < fim && !( q[0] == 0 && q[1] == 0 ) ) q++;
			p = q + 2;
		}
	}

	std::string MachineGuid(){
		HKEY k;
		char buf[64] = {};
		DWORD n = sizeof( buf ) - 1;
		if( RegOpenKeyExA( HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &k ) == ERROR_SUCCESS ){
			RegQueryValueExA( k, "MachineGuid", nullptr, nullptr, reinterpret_cast<BYTE*>( buf ), &n );
			RegCloseKey( k );
		}
		return buf;
	}

	void CalcularHwid(){
		std::lock_guard<std::mutex> g( g_lock );
		if( g_hwidPronto ) return;
		std::string uuid, placa;
		LerSmbios( uuid, placa );
		int cpu[4] = {};
		__cpuid( cpu, 1 );
		Sha256 s;
		s.Add( "CODEX-HWID-1", 12 );
		if( !uuid.empty() || !placa.empty() ){
			// só hardware: sobrevive a formatar o Windows
			s.Add( uuid.data(), uuid.size() ); s.Add( "|", 1 );
			s.Add( placa.data(), placa.size() ); s.Add( "|", 1 );
			s.AddU32( (uint32_t)cpu[0] );
		}else{
			std::string mg = MachineGuid();
			DWORD serie = 0;
			wchar_t win[MAX_PATH] = L"C:\\";
			GetWindowsDirectoryW( win, MAX_PATH );
			win[3] = 0;
			GetVolumeInformationW( win, nullptr, 0, &serie, nullptr, nullptr, nullptr, 0 );
			s.Add( mg.data(), mg.size() ); s.Add( "|", 1 );
			s.AddU32( serie ); s.AddU32( (uint32_t)cpu[0] );
		}
		s.End( g_hwid );
		g_hwidPronto = true;
		logger::Write( "Guardiao: computador identificado (%s)", uuid.empty() && placa.empty() ? "pelo Windows" : "pelo hardware" );
	}

	// ------------------------------------------------------------------ pacotes
	// (chamar com g_lock)
	void EnfileirarPulso(){
		if( g_mapNonce == 0 ) return;
		g_pulsoPendente = true;
		g_ultimoPulso = GetTickCount();
	}

	// Montado na thread principal logo antes de sair: "enviados" = tudo o que o SendPacket mandou até aqui,
	// na mesma ordem em que o servidor recebe. (chamar com g_lock)
	std::vector<uint8_t> MontarPulso(){
		uint32_t seq = ++g_seq, tick = GetTickCount(), flags = g_flags.load(), enviados = g_enviados.load();
		if( g_cifrarSolicitado ) flags |= FLAG_CIFRA; // "a partir deste pulso, tudo vai cifrado"
		Hmac h;
		h.Add( "GSYN", 4 ); h.AddU32( g_mapNonce ); h.AddU32( g_cnonce ); h.AddU32( seq ); h.AddU32( tick ); h.AddU32( flags ); h.AddU32( enviados ); h.Add( g_hwid, 32 );
		uint8_t mac[32];
		h.End( mac );
		std::vector<uint8_t> p;
		Poe16( p, PKT_MAP_PULSO ); Poe16( p, 92 );
		Poe32( p, g_mapNonce ); Poe32( p, g_cnonce ); Poe32( p, seq ); Poe32( p, tick ); Poe32( p, flags ); Poe32( p, enviados );
		p.insert( p.end(), g_hwid, g_hwid + 32 );
		p.insert( p.end(), mac, mac + 32 );
		return p;
	}

	// A sequência (seq) tem de crescer na ordem em que os pacotes chegam ao servidor: por isso é atribuída aqui, na
	// hora do envio (Poll), e não quando a ocorrência é detectada. (chamar com g_lock)
	std::vector<uint8_t> MontarOcorrencia( uint32_t codigo, const std::string& detalhe ){
		uint8_t det[DETALHE] = {};
		memcpy( det, detalhe.data(), detalhe.size() < DETALHE - 1 ? detalhe.size() : DETALHE - 1 );
		uint32_t seq = ++g_seq;
		Hmac h;
		h.Add( "GREP", 4 ); h.AddU32( g_mapNonce ); h.AddU32( seq ); h.AddU32( codigo ); h.Add( det, DETALHE );
		uint8_t mac[32];
		h.End( mac );
		std::vector<uint8_t> p;
		Poe16( p, PKT_MAP_OCORRENCIA ); Poe16( p, 112 );
		Poe32( p, g_mapNonce ); Poe32( p, seq ); Poe32( p, codigo );
		p.insert( p.end(), det, det + DETALHE );
		p.insert( p.end(), mac, mac + 32 );
		return p;
	}

	void EnfileirarOcorrencia( uint32_t codigo, const std::string& detalhe ){
		if( g_mapNonce == 0 ) g_ocorrenciasPendentes.emplace_back( codigo, detalhe ); // sem sessão no mapa ainda
		else g_ocorrFila.emplace_back( codigo, detalhe );
	}

	void DespejarPacotes( const char* motivo ); // packets_log.txt (definido mais adiante)

	// Ocorrência detectada (thread do Guardião): uma vez por código+detalhe
	void Ocorrencia( uint32_t codigo, const std::string& detalhe ){
		std::lock_guard<std::mutex> g( g_lock );
		if( !g_ocorridas.insert( std::to_string( codigo ) + ":" + detalhe ).second ) return;
		g_flags |= 1u << codigo;
		logger::Write( "Guardiao: ocorrencia %u (%s)", codigo, detalhe.c_str() );
		EnfileirarOcorrencia( codigo, detalhe );
		DespejarPacotes( ( "ocorrencia " + std::to_string( codigo ) ).c_str() );
	}

	void DesafioLogin( uint32_t nonce ){
		CalcularHwid();
		std::lock_guard<std::mutex> g( g_lock );
		g_mapNonce = 0;
		uint32_t cnonce = Aleatorio();
		Hmac h;
		h.Add( "GLOG", 4 ); h.AddU32( nonce ); h.AddU32( cnonce ); h.Add( g_hwid, 32 );
		uint8_t mac[32];
		h.End( mac );
		std::vector<uint8_t> p;
		Poe16( p, PKT_LOGIN_PROVA ); Poe16( p, 76 );
		Poe32( p, nonce ); Poe32( p, cnonce );
		p.insert( p.end(), g_hwid, g_hwid + 32 );
		p.insert( p.end(), mac, mac + 32 );
		g_saida.push_back( std::move( p ) );
	}

	void EnfileirarArquivos(); // resumo dos arquivos do jogo (definido na seção de integridade dos arquivos)
	void EnviarParteArquivos( uint32_t nonce, uint16_t idx );

	void DesafioMapa( uint32_t nonce, uint32_t flagsServidor ){
		CalcularHwid();
		std::lock_guard<std::mutex> g( g_lock );
		if( nonce != g_mapNonce ){
			g_mapNonce = nonce;
			g_cnonce = Aleatorio();
			g_pulsoEnviado = false;
		}
		g_cifrarSolicitado = ( flagsServidor & 1 ) != 0;
		EnfileirarPulso();
		EnfileirarArquivos();
		while( !g_ocorrenciasPendentes.empty() ){
			auto o = g_ocorrenciasPendentes.front();
			g_ocorrenciasPendentes.pop_front();
			EnfileirarOcorrencia( o.first, o.second );
		}
	}

	// ------------------------------------------------------------------ filtro do recv
	struct Fluxo {
		std::string retido;     // começo de pacote ainda incompleto (pode ser do Guardião)
		std::string entregar;   // bytes do cliente que não couberam no buffer dele
		uint32_t restante = 0;  // bytes do pacote atual (do cliente) ainda a passar
		bool primeiro = true;
		bool cru = false;       // enquadramento perdido: tudo passa direto
	};
	std::mutex g_fluxoLock;
	std::unordered_map<uintptr_t, Fluxo> g_fluxos;

	bool EhNosso( uint16_t id ){ return id == PKT_LOGIN_DESAFIO || id == PKT_MAP_DESAFIO || id == PKT_BLOQUEIO || id == PKT_ARQ_PEDIDO; }

	// Liga a cifra: chaves do cliente->servidor e servidor->cliente (mesma derivação do servidor). (chamar com g_lock)
	void AtivarCifra(){
		uint8_t k[32];
		std::lock_guard<std::mutex> c( g_criptoLock );
		Hmac a;
		a.Add( "GCSC", 4 ); a.AddU32( g_mapNonce ); a.AddU32( g_cnonce ); a.End( k );
		g_c2s.Iniciar( k );
		Hmac b;
		b.Add( "GCSS", 4 ); b.AddU32( g_mapNonce ); b.AddU32( g_cnonce ); b.End( k );
		g_s2c.Iniciar( k );
		SecureZeroMemory( k, sizeof( k ) );
		g_cifraAtiva = true;
		logger::Write( "Guardiao: cifra dos pacotes ativa" );
	}

	// Versão no título da janela (como o Gepard): data da compilação + "01", ex.: 2026112401
	std::wstring Versao(){
		static const char* meses = "JanFebMarAprMayJunJulAugSepOctNovDec";
		const char* d = __DATE__; // "Nov 24 2026"
		int mes = (int)( strstr( meses, std::string( d, 3 ).c_str() ) - meses ) / 3 + 1;
		wchar_t v[16];
		swprintf_s( v, L"%.4S%02d%02d01", d + 7, mes, atoi( d + 4 ) );
		return v;
	}

	// Ban por computador (@banpc): janela "Você foi bloqueado!" e o jogo fecha no OK, como no Gepard.
	// Roda dentro do recv do cliente: a janela é modal e o jogo não processa mais nada até fechar.
	void Bloqueado( uint32_t expira, uint64_t idPc, const std::string& motivoUtf8 ){
		std::wstring texto = L"Você foi bloqueado!";
		if( expira != 0 ){
			__time64_t t = expira;
			tm lt = {};
			wchar_t data[64] = L"";
			if( _localtime64_s( &lt, &t ) == 0 ) wcsftime( data, 64, L"%d/%m/%Y às %H:%M", &lt );
			texto += L"\n\nBloqueio até ";
			texto += data;
			texto += L".";
		}
		if( idPc != 0 ){
			texto += L"\n\nID do computador: " + std::to_wstring( idPc );
		}
		if( !motivoUtf8.empty() ){
			wchar_t mw[256] = {};
			// o servidor manda o motivo como foi gravado: UTF-8 (Daily/SQL) ou a página de código do jogo (digitado no chat)
			if( MultiByteToWideChar( CP_UTF8, MB_ERR_INVALID_CHARS, motivoUtf8.c_str(), (int)motivoUtf8.size(), mw, 255 ) == 0 )
				MultiByteToWideChar( 1252, 0, motivoUtf8.c_str(), (int)motivoUtf8.size(), mw, 255 );
			texto += L"\n\nMotivo: ";
			texto += mw;
		}
		logger::Write( "Guardiao: computador bloqueado pelo servidor (expira %u)", expira );
		DespejarPacotes( "bloqueio" );
		HWND dono = nullptr;
		DWORD pid = 0;
		GetWindowThreadProcessId( GetForegroundWindow(), &pid );
		if( pid == GetCurrentProcessId() ) dono = GetForegroundWindow();
		std::wstring titulo = L"Guardião :: " + Versao();
		int ret = MessageBoxW( dono, texto.c_str(), titulo.c_str(), MB_OK | MB_TOPMOST | MB_SETFOREGROUND | MB_TASKMODAL );
		logger::Write( "Guardiao: janela de bloqueio fechada (retorno %d, erro %lu)", ret, GetLastError() );
		TerminateProcess( GetCurrentProcess(), 0 );
	}

	void Tratar( uint16_t id, const uint8_t* p, size_t len ){
		if( len < 8 ) return;
		uint32_t nonce = Le32( p + 4 );
		if( id == PKT_BLOQUEIO ){ // o campo é a data de expiração; len >= 16: id do computador (8 bytes) e motivo (texto até o fim)
			uint64_t idPc = len >= 16 ? ( (uint64_t)Le32( p + 12 ) << 32 ) | Le32( p + 8 ) : 0;
			std::string motivo;
			if( len > 16 ) for( size_t i = 16; i < len && p[i]; i++ ) motivo.push_back( (char)p[i] );
			Bloqueado( nonce, idPc, motivo );
			return;
		}
		if( id == PKT_ARQ_PEDIDO ){
			std::lock_guard<std::mutex> g( g_lock );
			EnviarParteArquivos( nonce, len >= 10 ? Le16( p + 8 ) : 0 );
			return;
		}
		if( id == PKT_LOGIN_DESAFIO ) DesafioLogin( nonce );
		else if( id == PKT_MAP_DESAFIO ) DesafioMapa( nonce, len >= 12 ? Le32( p + 8 ) : 0 );
	}

	// ------------------------------------------------------------------ integridade do executável
	uintptr_t g_textIni = 0, g_textFim = 0;
	std::vector<uint64_t> g_paginas;               // hash de cada página de 4 KB do .text
	std::vector<std::atomic<uint8_t>>* g_mexidas = nullptr; // páginas alteradas pelo próprio framework
	using VirtualProtectFn = BOOL( WINAPI* )( LPVOID, SIZE_T, DWORD, PDWORD );
	VirtualProtectFn o_VirtualProtect = nullptr;

	uint64_t HashPagina( uintptr_t a, size_t n ){
		uint64_t h = 1469598103934665603ULL;
		const uint64_t* q = reinterpret_cast<const uint64_t*>( a );
		for( size_t i = 0; i < n / 8; i++ ){ h ^= q[i]; h *= 1099511628211ULL; }
		return h;
	}

	BOOL WINAPI Hook_VirtualProtect( LPVOID addr, SIZE_T size, DWORD prot, PDWORD old ){
		uintptr_t a = reinterpret_cast<uintptr_t>( addr );
		if( g_mexidas != nullptr && a < g_textFim && a + size > g_textIni ){
			uintptr_t ini = ( a < g_textIni ? g_textIni : a ) & ~(uintptr_t)0xFFF;
			uintptr_t fim = a + size > g_textFim ? g_textFim : a + size;
			for( uintptr_t pg = ini; pg < fim; pg += 0x1000 ) ( *g_mexidas )[( pg - g_textIni ) >> 12] = 1;
		}
		return o_VirtualProtect( addr, size, prot, old );
	}

	// Troca a entrada kernel32!VirtualProtect da tabela de importação do próprio framework
	void DesviarVirtualProtect( HINSTANCE self ){
		auto base = reinterpret_cast<uint8_t*>( self );
		auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>( base + reinterpret_cast<IMAGE_DOS_HEADER*>( base )->e_lfanew );
		const IMAGE_DATA_DIRECTORY& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
		if( dir.VirtualAddress == 0 ) return;
		FARPROC k32 = GetProcAddress( GetModuleHandleW( L"kernel32.dll" ), "VirtualProtect" );
		HMODULE kb = GetModuleHandleW( L"kernelbase.dll" );
		FARPROC kbase = kb ? GetProcAddress( kb, "VirtualProtect" ) : nullptr;
		for( auto imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>( base + dir.VirtualAddress ); imp->Name != 0; imp++ ){
			if( imp->FirstThunk == 0 ) continue;
			for( auto t = reinterpret_cast<IMAGE_THUNK_DATA*>( base + imp->FirstThunk ); t->u1.Function != 0; t++ ){
				FARPROC f = reinterpret_cast<FARPROC>( t->u1.Function );
				if( f != k32 && ( kbase == nullptr || f != kbase ) ) continue;
				// todas as entradas: a do próprio executável e a da interface embutida (tabela de importação na seção .codex)
				if( o_VirtualProtect == nullptr ) o_VirtualProtect = reinterpret_cast<VirtualProtectFn>( f );
				DWORD old;
				VirtualProtect( &t->u1.Function, sizeof( t->u1.Function ), PAGE_READWRITE, &old );
				t->u1.Function = reinterpret_cast<ULONG_PTR>( &Hook_VirtualProtect );
				VirtualProtect( &t->u1.Function, sizeof( t->u1.Function ), old, &old );
			}
		}
	}

	// Seção ".text" de uma imagem carregada (o executável do jogo ou o próprio módulo do Guardião)
	bool AcharTexto( HMODULE base, uintptr_t& ini, uintptr_t& fim ){
		auto b = reinterpret_cast<uint8_t*>( base );
		auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>( b + reinterpret_cast<IMAGE_DOS_HEADER*>( b )->e_lfanew );
		auto sec = IMAGE_FIRST_SECTION( nt );
		for( int i = 0; i < nt->FileHeader.NumberOfSections; i++ ){
			if( memcmp( sec[i].Name, ".text", 5 ) == 0 ){
				ini = reinterpret_cast<uintptr_t>( b ) + sec[i].VirtualAddress;
				fim = ini + ( ( sec[i].Misc.VirtualSize + 0xFFF ) & ~0xFFFu );
				return true;
			}
		}
		return false;
	}

	// O código do próprio Guardião mora na seção .codex do executável (não está no .text do jogo): sem esta faixa,
	// desligar o Guardião em memória (NOP nas funções dele) passaria despercebido.
	uintptr_t g_propriaIni = 0, g_propriaFim = 0;
	std::vector<uint64_t> g_propriaPaginas;

	void PrepararIntegridade( HINSTANCE self ){
		AcharTexto( GetModuleHandleW( nullptr ), g_textIni, g_textFim );
		if( g_textIni != 0 ) g_mexidas = new std::vector<std::atomic<uint8_t>>( ( g_textFim - g_textIni ) >> 12 );
		if( self != nullptr && AcharTexto( self, g_propriaIni, g_propriaFim ) && g_propriaIni == g_textIni ) g_propriaIni = g_propriaFim = 0; // carregado como o próprio exe
	}

	// Compara as páginas de uma faixa com a referência; mexidas = páginas que o próprio framework alterou (só no exe)
	void ConferirFaixa( uintptr_t ini, uintptr_t fim, std::vector<uint64_t>& paginas, std::vector<std::atomic<uint8_t>>* mexidas,
		std::vector<uint8_t>& suspeita, const char* rotulo ){
		size_t n = ( fim - ini ) >> 12;
		for( size_t i = 0; i < n; i++ ){
			uintptr_t pg = ini + ( i << 12 );
			uint64_t h = HashPagina( pg, 0x1000 );
			if( h == paginas[i] ){ suspeita[i] = 0; continue; }
			if( mexidas != nullptr && ( *mexidas )[i].exchange( 0 ) ){ // alteração do próprio framework
				paginas[i] = h;
				suspeita[i] = 0;
				continue;
			}
			if( ++suspeita[i] < 2 ) continue; // confirma na próxima volta
			char det[64];
			sprintf_s( det, "%s 0x%08X", rotulo, (unsigned)pg );
			Ocorrencia( COD_CODIGO, det );
			paginas[i] = h;
			suspeita[i] = 0;
		}
	}

	void ConferirIntegridade(){
		static std::vector<uint8_t> suspeitaExe, suspeitaPropria;
		if( g_textIni != 0 ){
			size_t n = ( g_textFim - g_textIni ) >> 12;
			if( g_paginas.empty() ){
				g_paginas.resize( n );
				suspeitaExe.assign( n, 0 );
				for( size_t i = 0; i < n; i++ ) g_paginas[i] = HashPagina( g_textIni + ( i << 12 ), 0x1000 );
				for( size_t i = 0; i < n; i++ ) ( *g_mexidas )[i] = 0;
			}else{
				ConferirFaixa( g_textIni, g_textFim, g_paginas, g_mexidas, suspeitaExe, "pagina" );
			}
		}
		if( g_propriaIni != 0 ){
			size_t n = ( g_propriaFim - g_propriaIni ) >> 12;
			if( g_propriaPaginas.empty() ){
				g_propriaPaginas.resize( n );
				suspeitaPropria.assign( n, 0 );
				for( size_t i = 0; i < n; i++ ) g_propriaPaginas[i] = HashPagina( g_propriaIni + ( i << 12 ), 0x1000 );
			}else{
				ConferirFaixa( g_propriaIni, g_propriaFim, g_propriaPaginas, nullptr, suspeitaPropria, "guardiao" );
			}
		}
	}

	// ------------------------------------------------------------------ arquivos do jogo (manifesto)
	// Hash GARQ1 de cada arquivo que o jogo carrega: GRFs, DLLs e o executável da pasta, DATA.INI e tudo em
	// data\ e System\. Calculado uma vez numa thread de baixa prioridade. Ao entrar no mapa vai UM pacote com o
	// resumo (SHA-256 de todos os hashes, 0x0C46); só se o servidor achar divergência ele pede os detalhes
	// (0x0C47) e o cliente manda as partes (0x0C48) uma de cada vez. O servidor compara com o manifesto
	// (tools/guardiao_manifesto.py, que tem a MESMA regra de hash):
	//   H = SHA-256( "GARQ1" || tamanho(u64) || conteúdo ), conteúdo =
	//     arquivo comum até 64 MiB: inteiro; maior: 16 janelas de 64 KiB em ((tam-64Ki)*k)/15, k = 0..15;
	//     GRF (cabeçalho "Master of Magic") até 192 MiB: inteiro; maior: cabeçalho (46 B) + tabela de arquivos
	//     (8 B de tamanhos + bloco comprimido) + as 16 janelas.
	constexpr uint64_t ARQ_LIMITE_COMUM = 64ull << 20;
	constexpr uint64_t ARQ_LIMITE_GRF = 192ull << 20;
	constexpr uint64_t ARQ_JANELA = 65536;
	constexpr size_t ARQ_PACOTE_MAX = 1100;   // o rAthena do NexusRO derruba o cliente cujo pacote não chega inteiro numa leitura

	struct ArqEntrada { std::string nome; uint8_t hash[32]; };
	std::vector<ArqEntrada> g_arqs;
	uint8_t g_arqResumo[32] = {};             // SHA-256 de (nome 0x00 hash[32]) em ordem de nome
	std::vector<std::pair<std::string, uint16_t>> g_arqBlocos; // detalhes já divididos em partes: entradas, quantidade
	std::atomic<bool> g_arqPronto{ false };
	uint32_t g_arqNonce = 0;                  // map-server para o qual o relatório já foi enfileirado

	bool LerEm( HANDLE h, uint64_t off, void* buf, DWORD n ){
		LARGE_INTEGER li;
		li.QuadPart = (LONGLONG)off;
		DWORD got = 0;
		return SetFilePointerEx( h, li, nullptr, FILE_BEGIN ) && ReadFile( h, buf, n, &got, nullptr ) && got == n;
	}

	bool SomarTrecho( HANDLE h, Sha256& s, uint64_t off, uint64_t n, std::vector<uint8_t>& buf ){
		while( n > 0 ){
			DWORD k = (DWORD)( n < buf.size() ? n : buf.size() );
			if( !LerEm( h, off, buf.data(), k ) ) return false;
			s.Add( buf.data(), k );
			off += k;
			n -= k;
		}
		return true;
	}

	enum class ResultadoHash { Ok, Ocupado, Falhou };

	// Ocupado = outro programa (o próprio jogo, abrindo as GRFs na partida, ou um antivírus) tem o arquivo bloqueado agora
	ResultadoHash HashArquivo( const std::wstring& caminho, bool ehGrf, uint8_t out[32] ){
		HANDLE h = CreateFileW( caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr );
		if( h == INVALID_HANDLE_VALUE ){
			DWORD e = GetLastError();
			return e == ERROR_SHARING_VIOLATION || e == ERROR_LOCK_VIOLATION ? ResultadoHash::Ocupado : ResultadoHash::Falhou;
		}
		LARGE_INTEGER tam;
		if( !GetFileSizeEx( h, &tam ) ){ CloseHandle( h ); return ResultadoHash::Falhou; }
		uint64_t size = (uint64_t)tam.QuadPart;
		Sha256 s;
		s.Add( "GARQ1", 5 );
		uint8_t t8[8];
		for( int i = 0; i < 8; i++ ) t8[i] = (uint8_t)( size >> ( i * 8 ) );
		s.Add( t8, 8 );
		std::vector<uint8_t> buf( 1 << 20 );
		uint8_t cab[46] = {};
		bool grf = ehGrf && size >= 54 && LerEm( h, 0, cab, 46 ) && memcmp( cab, "Master of Magic", 15 ) == 0;
		bool ok = true;
		if( size <= ( grf ? ARQ_LIMITE_GRF : ARQ_LIMITE_COMUM ) ){
			ok = SomarTrecho( h, s, 0, size, buf );
		}else{
			if( grf ){
				s.Add( cab, 46 );
				uint64_t pos = 46ull + Le32( cab + 30 );
				uint8_t tab[8];
				if( pos + 8 <= size && LerEm( h, pos, tab, 8 ) ){
					s.Add( tab, 8 );
					uint64_t comp = Le32( tab ), resto = size - pos - 8;
					ok = SomarTrecho( h, s, pos + 8, comp < resto ? comp : resto, buf );
				}
			}
			for( uint64_t k = 0; k < 16 && ok; k++ ) ok = SomarTrecho( h, s, ( ( size - ARQ_JANELA ) * k ) / 15, ARQ_JANELA, buf );
		}
		DWORD erro = GetLastError();
		CloseHandle( h );
		if( !ok ){
			logger::Write( "Guardiao: leitura falhou em %ls (erro %lu, tamanho %llu, grf %d)", caminho.c_str(), erro, (unsigned long long)size, (int)grf );
			return ResultadoHash::Falhou;
		}
		s.End( out );
		return ResultadoHash::Ok;
	}

	std::string Utf8( const std::wstring& w ){
		if( w.empty() ) return "";
		int n = WideCharToMultiByte( CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr );
		std::string s( n, '\0' );
		WideCharToMultiByte( CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr );
		return s;
	}

	// nome do manifesto: "/" como separador, só A-Z em minúsculas; nome longo vira "#" + 32 hex do SHA-256
	std::string NomeManifesto( std::wstring rel ){
		for( auto& c : rel ) if( c == L'\\' ) c = L'/';
		std::string n = Utf8( rel );
		for( auto& c : n ) if( c >= 'A' && c <= 'Z' ) c = (char)( c + 32 );
		if( n.size() > 200 ){
			Sha256 s;
			s.Add( n.data(), n.size() );
			uint8_t d[32];
			s.End( d );
			static const char* hx = "0123456789abcdef";
			std::string r = "#";
			for( int i = 0; i < 16; i++ ){ r.push_back( hx[d[i] >> 4] ); r.push_back( hx[d[i] & 15] ); }
			return r;
		}
		return n;
	}

	void ListarPasta( const std::wstring& raiz, const std::wstring& rel, std::vector<std::wstring>& out ){
		WIN32_FIND_DATAW fd;
		HANDLE f = FindFirstFileExW( ( raiz + L"\\" + rel + L"\\*" ).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0 );
		if( f == INVALID_HANDLE_VALUE ) return;
		do{
			if( wcscmp( fd.cFileName, L"." ) == 0 || wcscmp( fd.cFileName, L".." ) == 0 ) continue;
			std::wstring sub = rel + L"\\" + fd.cFileName;
			if( fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) ListarPasta( raiz, sub, out );
			else out.push_back( sub );
		}while( FindNextFileW( f, &fd ) );
		FindClose( f );
	}

	bool ExtensaoIgual( const std::wstring& nome, const wchar_t* ext ){
		size_t p = nome.find_last_of( L'.' );
		return p != std::wstring::npos && _wcsicmp( nome.c_str() + p, ext ) == 0;
	}

	DWORD WINAPI ThreadArquivos( LPVOID ){
		SetThreadPriority( GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL );
		DWORD ini = GetTickCount();
		wchar_t exe[MAX_PATH];
		GetModuleFileNameW( nullptr, exe, MAX_PATH );
		std::wstring raiz = exe;
		raiz.erase( raiz.find_last_of( L'\\' ) );
		std::wstring exeNome = exe + raiz.size() + 1;

		std::vector<std::wstring> rels;
		static const wchar_t* exts[] = { L".grf", L".dll", L".asi", L".exe", L".ocx", L".sys", L".m3d", L".ini", L".epi" };
		WIN32_FIND_DATAW fd;
		HANDLE f = FindFirstFileExW( ( raiz + L"\\*" ).c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, 0 );
		if( f != INVALID_HANDLE_VALUE ){
			do{
				if( fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) continue;
				for( const wchar_t* e : exts ) if( ExtensaoIgual( fd.cFileName, e ) ){ rels.push_back( fd.cFileName ); break; }
			}while( FindNextFileW( f, &fd ) );
			FindClose( f );
		}
		ListarPasta( raiz, L"data", rels );
		ListarPasta( raiz, L"system", rels );

		std::vector<ArqEntrada> lista;
		lista.reserve( rels.size() );
		std::vector<size_t> ocupados; // índices que estavam bloqueados: tenta de novo adiante
		unsigned ilegiveis = 0;
		for( const std::wstring& rel : rels ){
			ArqEntrada e;
			e.nome = _wcsicmp( rel.c_str(), exeNome.c_str() ) == 0 ? "@exe" : NomeManifesto( rel );
			memset( e.hash, 0, sizeof( e.hash ) );
			ResultadoHash r = HashArquivo( raiz + L"\\" + rel, ExtensaoIgual( rel, L".grf" ), e.hash );
			if( r == ResultadoHash::Ocupado ) ocupados.push_back( lista.size() );
			else if( r == ResultadoHash::Falhou ){ ilegiveis++; memset( e.hash, 0, sizeof( e.hash ) ); }
			lista.push_back( std::move( e ) );
		}
		// o jogo abre as GRFs na partida e o acesso fica bloqueado por alguns segundos: até ~60 s de tentativas
		for( int rodada = 0; rodada < 120 && !ocupados.empty(); rodada++ ){
			Sleep( 500 );
			for( size_t k = 0; k < ocupados.size(); ){
				size_t i = ocupados[k];
				ResultadoHash r = HashArquivo( raiz + L"\\" + rels[i], ExtensaoIgual( rels[i], L".grf" ), lista[i].hash );
				if( r == ResultadoHash::Ocupado ){ k++; continue; }
				if( r == ResultadoHash::Falhou ){ ilegiveis++; memset( lista[i].hash, 0, 32 ); }
				ocupados.erase( ocupados.begin() + k );
			}
		}
		for( size_t i : ocupados ){
			ilegiveis++;
			logger::Write( "Guardiao: arquivo bloqueado por outro programa: %s", lista[i].nome.c_str() );
		}
		std::sort( lista.begin(), lista.end(), []( const ArqEntrada& a, const ArqEntrada& b ){ return a.nome < b.nome; } );
		Sha256 resumo;
		for( const ArqEntrada& e : lista ){
			uint8_t zero = 0;
			resumo.Add( e.nome.data(), e.nome.size() );
			resumo.Add( &zero, 1 );
			resumo.Add( e.hash, 32 );
		}
		resumo.End( g_arqResumo );
		// detalhes em partes de até ARQ_PACOTE_MAX bytes
		constexpr size_t SOBRA = 4 + 4 + 1 + 1 + 2 + 32; // cabeçalho, nonce, parte, total, qtd, mac
		std::string atual;
		uint16_t qtd = 0;
		for( const ArqEntrada& e : lista ){
			size_t tam = 33 + e.nome.size();
			if( qtd > 0 && atual.size() + tam > ARQ_PACOTE_MAX - SOBRA ){
				g_arqBlocos.emplace_back( std::move( atual ), qtd );
				atual.clear();
				qtd = 0;
			}
			atual.append( reinterpret_cast<const char*>( e.hash ), 32 );
			atual.push_back( (char)e.nome.size() );
			atual.append( e.nome );
			qtd++;
		}
		if( qtd > 0 ) g_arqBlocos.emplace_back( std::move( atual ), qtd );
		g_arqs = std::move( lista );
		g_arqPronto = true;
		logger::Write( "Guardiao: %u arquivos do jogo verificados em %u ms (%u ilegiveis)", (unsigned)g_arqs.size(), (unsigned)( GetTickCount() - ini ), ilegiveis );
		return 0;
	}

	// Resumo dos arquivos (0x0C46) para o map-server atual. (chamar com g_lock)
	void EnfileirarArquivos(){
		if( !g_arqPronto || g_mapNonce == 0 || g_arqNonce == g_mapNonce || g_arqs.empty() ) return;
		g_arqNonce = g_mapNonce;
		uint16_t qtd = (uint16_t)g_arqs.size();
		Hmac h;
		uint8_t q[2] = { (uint8_t)qtd, (uint8_t)( qtd >> 8 ) };
		h.Add( "GRES", 4 ); h.AddU32( g_mapNonce ); h.Add( q, 2 ); h.Add( g_arqResumo, 32 );
		uint8_t mac[32];
		h.End( mac );
		std::vector<uint8_t> p;
		Poe16( p, PKT_MAP_ARQUIVOS ); Poe16( p, 74 );
		Poe32( p, g_mapNonce );
		Poe16( p, qtd );
		p.insert( p.end(), g_arqResumo, g_arqResumo + 32 );
		p.insert( p.end(), mac, mac + 32 );
		g_saida.push_back( std::move( p ) );
	}

	// O servidor pediu os detalhes (0x0C47): manda a parte "idx" (0x0C48). Uma por vez: o servidor pede a próxima
	// ao receber esta. (chamar com g_lock)
	void EnviarParteArquivos( uint32_t nonce, uint16_t idx ){
		if( !g_arqPronto || nonce != g_mapNonce || idx >= g_arqBlocos.size() || g_arqBlocos.size() > 255 ) return;
		const std::string& ent = g_arqBlocos[idx].first;
		uint16_t n = g_arqBlocos[idx].second;
		uint8_t parte = (uint8_t)idx, total = (uint8_t)g_arqBlocos.size();
		Hmac h;
		uint8_t q[2] = { (uint8_t)n, (uint8_t)( n >> 8 ) };
		h.Add( "GFIL", 4 ); h.AddU32( nonce ); h.Add( &parte, 1 ); h.Add( &total, 1 ); h.Add( q, 2 ); h.Add( ent.data(), ent.size() );
		uint8_t mac[32];
		h.End( mac );
		std::vector<uint8_t> p;
		Poe16( p, PKT_MAP_ARQ_PARTE ); Poe16( p, (uint16_t)( 4 + 4 + 1 + 1 + 2 + ent.size() + 32 ) );
		Poe32( p, nonce );
		p.push_back( parte ); p.push_back( total );
		Poe16( p, n );
		p.insert( p.end(), ent.begin(), ent.end() );
		p.insert( p.end(), mac, mac + 32 );
		g_saida.push_back( std::move( p ) );
	}

	// ------------------------------------------------------------------ destinos de conexão permitidos
	// O cliente só deve conectar onde o servidor mandou: o login-server do data\clientinfo.xml (e sclientinfo.xml), os
	// char-servers da lista do login (0x0AC4) e os map-servers anunciados pelo char-server (0x0071/0x0AC5) ou numa
	// troca de servidor de mapa (0x0092/0x0AC7). Outro destino (proxy local, redirecionamento) vira ocorrência 10.
	struct Destino { uint32_t ip; uint16_t porta; };
	std::mutex g_destLock;
	std::vector<Destino> g_destinos;
	bool g_destInfoLido = false;

	// IPv4 em "ordem de rede" (como no sockaddr_in) a partir de "a.b.c.d" ou de um nome (gethostbyname)
	std::vector<uint32_t> ResolverNome( const std::string& nome ){
		std::vector<uint32_t> r;
		if( nome.empty() ) return r;
		unsigned a, b, c, d;
		if( sscanf_s( nome.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d ) == 4 && a < 256 && b < 256 && c < 256 && d < 256 ){
			r.push_back( a | ( b << 8 ) | ( c << 16 ) | ( d << 24 ) );
			return r;
		}
		HMODULE ws = GetModuleHandleW( L"ws2_32.dll" );
		using GetHostByName = hostent*( WSAAPI* )( const char* );
		auto f = ws ? reinterpret_cast<GetHostByName>( GetProcAddress( ws, "gethostbyname" ) ) : nullptr;
		if( f == nullptr ) return r;
		hostent* h = f( nome.c_str() );
		if( h != nullptr && h->h_addrtype == AF_INET ){
			for( char** p = h->h_addr_list; *p != nullptr; ++p ){
				uint32_t v;
				memcpy( &v, *p, 4 );
				r.push_back( v );
			}
		}
		return r;
	}

	void AnotarDestino( uint32_t ip, uint16_t porta ){
		if( ip == 0 ) return;
		std::lock_guard<std::mutex> g( g_destLock );
		for( const Destino& d : g_destinos ) if( d.ip == ip && d.porta == porta ) return;
		g_destinos.push_back( { ip, porta } );
	}

	// <address>host</address> ... <port>N</port> de um clientinfo.xml (lido do disco; se não existir, o jogo usa o da GRF)
	void LerClientinfo( const std::wstring& caminho ){
		HANDLE h = CreateFileW( caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr );
		if( h == INVALID_HANDLE_VALUE ) return;
		std::string txt( 65536, '\0' );
		DWORD got = 0;
		ReadFile( h, &txt[0], (DWORD)txt.size(), &got, nullptr );
		CloseHandle( h );
		txt.resize( got );
		size_t pos = 0;
		for( ;; ){
			size_t a = txt.find( "<address>", pos );
			if( a == std::string::npos ) break;
			size_t fimA = txt.find( "</address>", a );
			size_t p = txt.find( "<port>", fimA == std::string::npos ? a : fimA );
			if( fimA == std::string::npos || p == std::string::npos ) break;
			std::string host = txt.substr( a + 9, fimA - ( a + 9 ) );
			while( !host.empty() && isspace( (unsigned char)host.back() ) ) host.pop_back();
			while( !host.empty() && isspace( (unsigned char)host.front() ) ) host.erase( 0, 1 );
			uint16_t porta = (uint16_t)atoi( txt.c_str() + p + 6 );
			for( uint32_t ip : ResolverNome( host ) ) AnotarDestino( ip, porta );
			pos = p + 6;
		}
	}

	std::wstring g_pastaWindows, g_pastaCliente;
	// ------------------------------------------------------------------ sprites das classes e cursor (como o gepard.grf)
	// Referência gravada pelo tools/guardiao_sprites.py: para cada arquivo protegido, o hash do nome (FNV-1a 64 do nome em
	// minúsculas, "\") e os 16 primeiros bytes do SHA-256 do conteúdo que o jogo enxerga (pasta data\ primeiro, depois as
	// GRFs na ordem do DATA.INI). Zerado = o original não é legível por este módulo (criptografado/LZMA): só confere o nome.
	constexpr size_t REF_MAX = 4096;
	struct RefSprite { uint64_t nome; uint8_t h[16]; };
	struct RefSprites { char magic[12]; uint32_t n; RefSprite e[REF_MAX]; };
	volatile RefSprites g_ref = { { 'C', 'O', 'D', 'E', 'X', '_', 'S', 'P', 'R', 'T', '0', '1' }, 0, {} };

	uint64_t HashNome( const std::string& nome ){
		uint64_t h = 1469598103934665603ULL;
		for( unsigned char c : nome ){
			if( c == '/' ) c = '\\';
			else if( c >= 'A' && c <= 'Z' ) c += 32;
			h ^= c;
			h *= 1099511628211ULL;
		}
		return h;
	}

	bool LerTrecho( HANDLE f, uint64_t off, void* dst, DWORD n ){
		LARGE_INTEGER li;
		li.QuadPart = (LONGLONG)off;
		DWORD lido = 0;
		return SetFilePointerEx( f, li, nullptr, FILE_BEGIN ) && ReadFile( f, dst, n, &lido, nullptr ) && lido == n;
	}

	std::string NomeAscii( const std::string& n ){
		std::string r;
		for( unsigned char c : n ) r.push_back( c < 128 && c >= 32 ? (char)c : '?' );
		size_t b = r.find_last_of( '\\' );
		return b == std::string::npos ? r : r.substr( b + 1 );
	}

	struct EstadoSprites {
		std::vector<bool> visto;
		std::unordered_map<uint64_t, size_t> idx;
		int divergentes = 0, ilegiveis = 0, conferidos = 0;
		std::string primeiro, grfRuim;
	};

	void Divergiu( EstadoSprites& e, const std::string& nome, const char* motivo ){
		e.divergentes++;
		if( e.primeiro.empty() ) e.primeiro = std::string( motivo ) + " " + NomeAscii( nome );
	}

	// compara o conteúdo (já lido) com a referência da entrada
	void ConferirConteudo( EstadoSprites& e, size_t i, const std::string& nome, const uint8_t* d, size_t n ){
		const RefSprite& r = const_cast<const RefSprite&>( g_ref.e[i] );
		Sha256 s;
		s.Add( d, n );
		uint8_t out[32];
		s.End( out );
		e.conferidos++;
		if( memcmp( out, const_cast<const uint8_t*>( r.h ), 16 ) != 0 ) Divergiu( e, nome, "alterado" );
	}

	bool RefLegivel( size_t i ){
		const uint8_t* h = const_cast<const uint8_t*>( g_ref.e[i].h );
		for( int k = 0; k < 16; k++ ) if( h[k] ) return true;
		return false;
	}

	void VarrerPasta( EstadoSprites& e, const std::wstring& raiz, const std::wstring& rel ){
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW( ( raiz + rel + L"*" ).c_str(), &fd );
		if( h == INVALID_HANDLE_VALUE ) return;
		do{
			std::wstring nome = fd.cFileName;
			if( nome == L"." || nome == L".." ) continue;
			if( fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ){
				VarrerPasta( e, raiz, rel + nome + L"\\" );
				continue;
			}
			std::wstring relw = rel + nome;
			char cp[600];
			int n = WideCharToMultiByte( 949, 0, relw.c_str(), (int)relw.size(), cp, sizeof( cp ), nullptr, nullptr );
			if( n <= 0 ) continue;
			std::string nm( cp, n );
			auto it = e.idx.find( HashNome( nm ) );
			if( it == e.idx.end() || e.visto[it->second] ) continue;
			e.visto[it->second] = true;
			HANDLE f = CreateFileW( ( raiz + relw ).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr );
			if( f == INVALID_HANDLE_VALUE ){ e.ilegiveis++; continue; }
			LARGE_INTEGER sz;
			std::vector<uint8_t> d;
			if( GetFileSizeEx( f, &sz ) && sz.QuadPart < ( 64 << 20 ) ){
				d.resize( (size_t)sz.QuadPart );
				if( !LerTrecho( f, 0, d.data(), (DWORD)d.size() ) ) d.clear();
			}
			CloseHandle( f );
			if( d.empty() ) e.ilegiveis++;
			else if( RefLegivel( it->second ) ) ConferirConteudo( e, it->second, nm, d.data(), d.size() );
		}while( FindNextFileW( h, &fd ) );
		FindClose( h );
	}

	void VarrerGrf( EstadoSprites& e, const std::wstring& caminho ){
		HANDLE f = CreateFileW( caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr );
		if( f == INVALID_HANDLE_VALUE ) return;
		uint8_t cab[46];
		bool ok = LerTrecho( f, 0, cab, 46 ); // o magic varia (Master of Magic, Event Horizon): vale o campo de versão
		uint32_t versao = ok ? *reinterpret_cast<uint32_t*>( cab + 42 ) : 0;
		uint64_t off = 0;
		if( versao == 0x200 ) off = *reinterpret_cast<uint32_t*>( cab + 30 );
		else if( versao == 0x300 ) off = *reinterpret_cast<uint64_t*>( cab + 30 );
		else ok = false;
		if( !ok && e.grfRuim.empty() ){ // formato que o jogo não carrega (ou arquivo que não é GRF)
			std::string nm;
			for( wchar_t c : caminho.substr( caminho.find_last_of( L'\\' ) + 1 ) ) nm.push_back( c < 128 ? (char)c : '?' );
			e.grfRuim = nm;
		}
		std::vector<uint8_t> tabela;
		if( ok ){
			uint64_t pos = 46 + off + ( versao == 0x300 ? 4 : 0 );
			uint32_t tam[2];
			if( LerTrecho( f, pos, tam, 8 ) && tam[0] < ( 256u << 20 ) && tam[1] < ( 512u << 20 ) ){
				std::vector<uint8_t> comp( tam[0] );
				tabela.resize( tam[1] );
				mz_ulong n = tam[1];
				if( !LerTrecho( f, pos + 8, comp.data(), tam[0] ) || mz_uncompress( tabela.data(), &n, comp.data(), tam[0] ) != MZ_OK || n != tam[1] ) tabela.clear();
			}
		}
		const size_t ent = versao == 0x300 ? 21 : 17;
		size_t p = 0;
		int achados = 0;
		while( p < tabela.size() ){
			size_t fim = p;
			while( fim < tabela.size() && tabela[fim] ) fim++;
			if( fim + 1 + ent > tabela.size() ) break;
			std::string nome( reinterpret_cast<char*>( &tabela[p] ), fim - p );
			const uint8_t* q = &tabela[fim + 1];
			p = fim + 1 + ent;
			uint32_t cl = *reinterpret_cast<const uint32_t*>( q ), cla = *reinterpret_cast<const uint32_t*>( q + 4 ), rl = *reinterpret_cast<const uint32_t*>( q + 8 );
			uint8_t fl = q[12];
			uint64_t eoff = versao == 0x300 ? *reinterpret_cast<const uint64_t*>( q + 13 ) : *reinterpret_cast<const uint32_t*>( q + 13 );
			if( !( fl & 1 ) ) continue;
			auto it = e.idx.find( HashNome( nome ) );
			if( it == e.idx.end() || e.visto[it->second] ) continue;
			e.visto[it->second] = true; // a primeira GRF da ordem do DATA.INI é a que o jogo usa
			achados++;
			if( !RefLegivel( it->second ) ) continue;
			std::vector<uint8_t> raw( cla ), d;
			bool lido = ( fl & 6 ) == 0 && rl < ( 64u << 20 ) && cl <= cla && LerTrecho( f, 46 + eoff, raw.data(), cla );
			if( lido ){
				d.resize( rl );
				mz_ulong n = rl;
				if( mz_uncompress( d.data(), &n, raw.data(), cl ) != MZ_OK || n != rl ) lido = false;
			}
			if( !lido ) Divergiu( e, nome, "ilegivel" );
			else ConferirConteudo( e, it->second, nome, d.data(), d.size() );
		}
		logger::Write( "Guardiao: GRF v%X tabela %u bytes, %d entradas protegidas", versao, (unsigned)tabela.size(), achados );
		CloseHandle( f );
	}

	std::vector<std::wstring> GrfsDoIni(){
		std::vector<std::wstring> r;
		wchar_t b[MAX_PATH];
		for( int i = 0; i < 64; i++ ){
			wchar_t k[8];
			swprintf( k, 8, L"%d", i );
			GetPrivateProfileStringW( L"Data", k, L"", b, MAX_PATH, ( g_pastaCliente + L"DATA.INI" ).c_str() );
			if( !b[0] ) continue;
			std::wstring nome = b;
			if( nome.find( L':' ) != std::wstring::npos || nome.find( L".." ) != std::wstring::npos || nome[0] == L'\\' || nome[0] == L'/' ){
				std::string nm;
				for( wchar_t c : nome ) nm.push_back( c < 128 ? (char)c : '?' );
				Ocorrencia( COD_GRF, "caminho fora do cliente " + nm.substr( 0, 40 ) ); // DATA.INI apontando para fora da pasta
				continue;
			}
			r.push_back( g_pastaCliente + nome );
		}
		return r;
	}

	void ConferirSprites(){
		uint32_t n = g_ref.n;
		if( n == 0 || n > REF_MAX ) return;
		EstadoSprites e;
		e.visto.assign( n, false );
		for( size_t i = 0; i < n; i++ ) e.idx[const_cast<const RefSprite&>( g_ref.e[i] ).nome] = i;
		VarrerPasta( e, g_pastaCliente, L"data\\" );
		for( const auto& g : GrfsDoIni() ) VarrerGrf( e, g );
		if( !e.grfRuim.empty() ) Ocorrencia( COD_GRF, "formato nao suportado " + e.grfRuim );
		size_t faltam = 0;
		for( size_t i = 0; i < n; i++ ) if( !e.visto[i] ) faltam++;
		logger::Write( "Guardiao: sprites e cursor: %d conferidos, %d divergentes, %d ilegiveis, %u ausentes", e.conferidos, e.divergentes, e.ilegiveis, (unsigned)faltam );
		if( e.divergentes > 0 ) Ocorrencia( COD_SPRITE, e.primeiro + " (" + std::to_string( e.divergentes ) + ")" );
		else if( faltam > 0 ) Ocorrencia( COD_SPRITE, "ausentes " + std::to_string( faltam ) );
	}

	void ConferirDrivers();
	DWORD WINAPI ThreadSprites( LPVOID ){
		Sleep( 4000 ); // depois do carregamento do jogo
		for( ;; ){
			ConferirDrivers();
			ConferirSprites();
			Sleep( 10 * 60 * 1000 );
		}
	}

	// ------------------------------------------------------------------ drivers de ferramentas de trapaça (código 13)
	void ConferirDrivers(){
		using NtQSI = LONG( NTAPI* )( ULONG, PVOID, ULONG, PULONG );
		auto q = reinterpret_cast<NtQSI>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "NtQuerySystemInformation" ) );
		if( q == nullptr ) return;
		std::vector<uint8_t> buf( 1 << 18 );
		ULONG preciso = 0;
		LONG st;
		while( ( st = q( 11 /*SystemModuleInformation*/, buf.data(), (ULONG)buf.size(), &preciso ) ) == (LONG)0xC0000004 && buf.size() < ( 16u << 20 ) ) buf.resize( buf.size() * 2 );
		if( st < 0 ) return;
		struct Mod { PVOID Section, MappedBase, ImageBase; ULONG ImageSize, Flags; USHORT Ordem, Init, Cont, OffNome; UCHAR Caminho[256]; };
		ULONG n = *reinterpret_cast<ULONG*>( buf.data() );
		const Mod* m = reinterpret_cast<const Mod*>( buf.data() + sizeof( ULONG ) * 2 ); // 8 bytes: contagem + alinhamento (layout x64 do WOW64)
		static const std::vector<std::string> nomes = { GS( "dbk64" ), GS( "dbk32" ), GS( "cedriver" ), GS( "kprocesshacker" ), GS( "systeminformer" ),
			GS( "speedhack" ), GS( "cheatengine" ), GS( "hyperbone" ), GS( "wpedriver" ) };
		int vistos = 0;
		for( ULONG i = 0; i < n && ( reinterpret_cast<const uint8_t*>( m + i + 1 ) <= buf.data() + buf.size() ); i++ ){
			if( m[i].OffNome >= 256 ) break;
			vistos++;
			std::string nome( reinterpret_cast<const char*>( m[i].Caminho ) + m[i].OffNome );
			for( auto& c : nome ) c = (char)tolower( (unsigned char)c );
			for( const auto& d : nomes ) if( nome.find( d ) != std::string::npos ) Ocorrencia( COD_DRIVER, nome.substr( 0, 40 ) );
		}
		logger::Write( "Guardiao: %d drivers conferidos", vistos );
	}

	// ------------------------------------------------------------------ registro dos últimos pacotes (packets_log.txt) e crash_log.txt
	struct RegPacote { uint32_t tick; uint16_t id, len; };
	RegPacote g_pacotes[256] = {};
	std::atomic<uint32_t> g_nPacotes{ 0 };
	std::atomic<DWORD> g_ultimoDespejo{ 0 };

	void RegistrarPacote( uint16_t id, int len ){
		uint32_t i = g_nPacotes++ & 255;
		g_pacotes[i] = { GetTickCount(), id, (uint16_t)len };
	}

	std::wstring PastaLog(){
		std::wstring d = g_pastaCliente + L"savedata\\";
		CreateDirectoryW( d.c_str(), nullptr );
		d += L"guardiao\\";
		CreateDirectoryW( d.c_str(), nullptr );
		return d;
	}

	void DespejarPacotes( const char* motivo ){
		DWORD agora = GetTickCount();
		DWORD ant = g_ultimoDespejo.load();
		if( ant != 0 && agora - ant < 60000 ) return; // no máximo um por minuto
		g_ultimoDespejo = agora;
		FILE* f = nullptr;
		if( _wfopen_s( &f, ( PastaLog() + L"packets_log.txt" ).c_str(), L"w" ) != 0 || f == nullptr ) return;
		SYSTEMTIME t;
		GetLocalTime( &t );
		fprintf( f, "Guardiao %s - %04d-%02d-%02d %02d:%02d:%02d - motivo: %s\n", GUARDIAO_VERSAO, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, motivo );
		fprintf( f, "Ultimos pacotes enviados pelo jogo (id, bytes, ha quantos ms):\n" );
		uint32_t total = g_nPacotes.load();
		uint32_t ini = total > 256 ? total - 256 : 0;
		for( uint32_t i = ini; i < total; i++ ){
			const RegPacote& r = g_pacotes[i & 255];
			fprintf( f, "%04X %u %lu\n", r.id, r.len, (unsigned long)( agora - r.tick ) );
		}
		fclose( f );
	}

	LPTOP_LEVEL_EXCEPTION_FILTER g_filtroAnterior = nullptr;
	LONG WINAPI FiltroCrash( EXCEPTION_POINTERS* ep ){
		static std::atomic<bool> dentro{ false };
		if( !dentro.exchange( true ) ){
			FILE* f = nullptr;
			if( _wfopen_s( &f, ( PastaLog() + L"crash_log.txt" ).c_str(), L"w" ) == 0 && f != nullptr ){
				SYSTEMTIME t;
				GetLocalTime( &t );
				HMODULE mod = nullptr;
				wchar_t nm[MAX_PATH] = L"?";
				GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR)ep->ExceptionRecord->ExceptionAddress, &mod );
				if( mod ) GetModuleFileNameW( mod, nm, MAX_PATH );
				fprintf( f, "Guardiao %s - O jogo travou - %04d-%02d-%02d %02d:%02d:%02d\n", GUARDIAO_VERSAO, t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond );
				fprintf( f, "Excecao %08lX em %p (%ls + 0x%lX)\n", ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress, nm,
					(unsigned long)( reinterpret_cast<uintptr_t>( ep->ExceptionRecord->ExceptionAddress ) - reinterpret_cast<uintptr_t>( mod ) ) );
#ifdef _M_IX86
				const CONTEXT* c = ep->ContextRecord;
				fprintf( f, "EAX=%08lX EBX=%08lX ECX=%08lX EDX=%08lX ESI=%08lX EDI=%08lX EBP=%08lX ESP=%08lX EIP=%08lX\n", c->Eax, c->Ebx, c->Ecx, c->Edx, c->Esi, c->Edi, c->Ebp, c->Esp, c->Eip );
#endif
				fclose( f );
			}
			g_ultimoDespejo = 0;
			DespejarPacotes( "crash" );
		}
		return g_filtroAnterior ? g_filtroAnterior( ep ) : EXCEPTION_CONTINUE_SEARCH;
	}

	// ------------------------------------------------------------------ ambiente (Sandboxie, Wine, modo de teste do Windows)
	void ConferirAmbiente(){
		if( GetModuleHandleW( L"SbieDll.dll" ) != nullptr ) Ocorrencia( COD_AMBIENTE, "sandboxie" );
		HMODULE nt = GetModuleHandleW( L"ntdll.dll" );
		using WineVersao = const char*( __cdecl* )();
		auto wine = nt ? reinterpret_cast<WineVersao>( GetProcAddress( nt, "wine_get_version" ) ) : nullptr;
		if( wine != nullptr ){
			const char* v = wine();
			Ocorrencia( COD_AMBIENTE, std::string( "wine " ) + ( v ? v : "" ) );
		}
		// SystemCodeIntegrityInformation: opção 0x02 = modo de teste (assinatura de driver desligada), 0x80 = modo de depuração
		using NtQSI = LONG( NTAPI* )( ULONG, PVOID, ULONG, PULONG );
		auto q = nt ? reinterpret_cast<NtQSI>( GetProcAddress( nt, "NtQuerySystemInformation" ) ) : nullptr;
		if( q != nullptr ){
			struct { ULONG Length; ULONG Options; } ci = { sizeof( ci ), 0 };
			LONG st = q( 103, &ci, sizeof( ci ), nullptr );
			logger::Write( "Guardiao: ambiente: integridade de codigo 0x%lX (status 0x%lX)", ci.Options, (unsigned long)st );
			if( st == 0 ){
				if( ci.Options & 0x02 ) Ocorrencia( COD_AMBIENTE, "windows em modo de teste" );
				if( ci.Options & 0x80 ) Ocorrencia( COD_AMBIENTE, "windows em modo de depuracao" );
			}
		}
	}

	// ------------------------------------------------------------------ Thor (anti-cheat adicional)
	// O Thor entra no processo pelo ThorLauncher (DLL carregada antes do jogo rodar). Sem ele, a DLL não está aqui:
	// avisa o servidor, que decide (exigir_thor/expulsar). A DLL precisa estar na pasta thor\ do cliente, que o manifesto de arquivos confere.
	void ConferirThor(){
		HMODULE m = GetModuleHandleW( L"thorsecurity.dll" );
		if( m == nullptr ){ Ocorrencia( COD_THOR, "ausente" ); return; }
		wchar_t caminho[MAX_PATH * 2] = {};
		DWORD n = GetModuleFileNameW( m, caminho, (DWORD)( sizeof( caminho ) / sizeof( caminho[0] ) ) );
		std::wstring c( caminho, n );
		for( auto& ch : c ) ch = towlower( ch );
		const std::wstring esperado = g_pastaCliente + L"thor\\thorsecurity.dll";
		if( n == 0 || c != esperado ) Ocorrencia( COD_THOR, "fora da pasta thor" );
	}

	// ------------------------------------------------------------------ ferramentas abertas
	struct Ferramenta { std::string nome; uint32_t codigo; };
	// trecho do nome do executável (minúsculas)
	const std::vector<Ferramenta>& Ferramentas(){
	static const std::vector<Ferramenta> v = {
		{ GS( "cheatengine" ), COD_TRAPACA }, { GS( "cheat engine" ), COD_TRAPACA }, { GS( "artmoney" ), COD_TRAPACA }, { GS( "tsearch" ), COD_TRAPACA },
		{ GS( "wpe pro" ), COD_TRAPACA }, { GS( "wpepro" ), COD_TRAPACA }, { GS( "rpe.exe" ), COD_TRAPACA }, { GS( "reclass" ), COD_TRAPACA },
		{ GS( "squalr" ), COD_TRAPACA }, { GS( "speedhack" ), COD_TRAPACA }, { GS( "packeteditor" ), COD_TRAPACA }, { GS( "kamikaze" ), COD_TRAPACA },
		{ GS( "autohotkey" ), COD_AUTOMACAO }, { GS( "tinytask" ), COD_AUTOMACAO }, { GS( "macrorecorder" ), COD_AUTOMACAO }, { GS( "macro recorder" ), COD_AUTOMACAO },
		{ GS( "jitbit" ), COD_AUTOMACAO }, { GS( "pulover" ), COD_AUTOMACAO }, { GS( "openkore" ), COD_AUTOMACAO }, { GS( "wxstart" ), COD_AUTOMACAO },
		{ GS( "autoit3" ), COD_AUTOMACAO }, { GS( "quickmacro" ), COD_AUTOMACAO }, { GS( "macrogamer" ), COD_AUTOMACAO }, { GS( "keyran" ), COD_AUTOMACAO },
		{ GS( "x32dbg" ), COD_ANALISE }, { GS( "x64dbg" ), COD_ANALISE }, { GS( "x96dbg" ), COD_ANALISE }, { GS( "ollydbg" ), COD_ANALISE },
		{ GS( "ida.exe" ), COD_ANALISE }, { GS( "ida64" ), COD_ANALISE }, { GS( "idaq" ), COD_ANALISE }, { GS( "windbg" ), COD_ANALISE },
		{ GS( "processhacker" ), COD_ANALISE }, { GS( "systeminformer" ), COD_ANALISE }, { GS( "httpdebugger" ), COD_ANALISE }, { GS( "dnspy" ), COD_ANALISE },
		{ GS( "immunitydebugger" ), COD_ANALISE },
		{ GS( "4rtools" ), COD_AUTOMACAO }, { GS( "4r tools" ), COD_AUTOMACAO }, { GS( "ragnatools" ), COD_AUTOMACAO }, { GS( "rotools" ), COD_AUTOMACAO },
		{ GS( "autopot" ), COD_AUTOMACAO }, { GS( "autobuff" ), COD_AUTOMACAO }, { GS( "smartmacro" ), COD_AUTOMACAO }, { GS( "xkore" ), COD_AUTOMACAO },
	};
	return v; }
	// trecho do título de janela (minúsculas)
	const std::vector<Ferramenta>& JanelasProibidas(){
	static const std::vector<Ferramenta> v = {
		{ GS( "cheat engine" ), COD_TRAPACA }, { GS( "artmoney" ), COD_TRAPACA }, { GS( "wpe pro" ), COD_TRAPACA }, { GS( "reclass" ), COD_TRAPACA },
		{ GS( "x64dbg" ), COD_ANALISE }, { GS( "x32dbg" ), COD_ANALISE }, { GS( "ollydbg" ), COD_ANALISE }, { GS( "openkore" ), COD_AUTOMACAO },
		{ GS( "4rtools" ), COD_AUTOMACAO }, { GS( "4r tools" ), COD_AUTOMACAO },
	};
	return v; }

	std::string Minusculo( const wchar_t* w ){
		std::string s;
		for( ; *w; w++ ) s.push_back( *w < 128 ? (char)towlower( *w ) : '?' );
		return s;
	}

	std::wstring CaminhoProcesso( DWORD pid ); // definido adiante

	// Identidade de um programa em execução: 32 primeiros caracteres hex do SHA-256 do ARQUIVO do processo (o servidor
	// libera pelo hash em conf/import/guardiao_permitidos.txt; um programa com o mesmo nome e outro conteúdo não passa).
	// Zeros = não foi possível ler (processo protegido): nunca bate com uma liberação.
	std::string IdentidadeProcesso( DWORD pid ){
		static std::unordered_map<DWORD, std::pair<std::wstring, std::string>> cache;
		static std::mutex trava;
		std::wstring caminho = CaminhoProcesso( pid );
		const std::string zeros( 32, '0' );
		if( caminho.empty() ) return zeros;
		{
			std::lock_guard<std::mutex> g( trava );
			auto it = cache.find( pid );
			if( it != cache.end() && it->second.first == caminho ) return it->second.second;
		}
		std::string id = zeros;
		HANDLE f = CreateFileW( caminho.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr );
		if( f != INVALID_HANDLE_VALUE ){
			LARGE_INTEGER tam;
			if( GetFileSizeEx( f, &tam ) && tam.QuadPart > 0 && tam.QuadPart <= ( 256ll << 20 ) ){
				Sha256 h;
				std::vector<uint8_t> bloco( 1 << 20 );
				DWORD lido = 0;
				bool ok = true;
				for( LONGLONG resta = tam.QuadPart; resta > 0 && ok; ){
					DWORD pedir = (DWORD)std::min<LONGLONG>( resta, (LONGLONG)bloco.size() );
					ok = ReadFile( f, bloco.data(), pedir, &lido, nullptr ) && lido == pedir;
					if( ok ){ h.Add( bloco.data(), lido ); resta -= lido; }
				}
				if( ok ){
					uint8_t out[32];
					h.End( out );
					static const char* hex = "0123456789abcdef";
					id.clear();
					for( int i = 0; i < 16; i++ ){ id.push_back( hex[out[i] >> 4] ); id.push_back( hex[out[i] & 15] ); }
				}
			}
			CloseHandle( f );
		}
		std::lock_guard<std::mutex> g( trava );
		cache[pid] = { caminho, id };
		return id;
	}

	void ConferirProcessos(){
		HANDLE snap = CreateToolhelp32Snapshot( TH32CS_SNAPPROCESS, 0 );
		if( snap == INVALID_HANDLE_VALUE ) return;
		PROCESSENTRY32W pe = { sizeof( pe ) };
		for( BOOL ok = Process32FirstW( snap, &pe ); ok; ok = Process32NextW( snap, &pe ) ){
			std::string nome = Minusculo( pe.szExeFile );
			for( const Ferramenta& f : Ferramentas() ){
				if( nome.find( f.nome ) != std::string::npos ){ Ocorrencia( f.codigo, IdentidadeProcesso( pe.th32ProcessID ) + " " + nome.substr( 0, 30 ) ); break; }
			}
		}
		CloseHandle( snap );
	}

	BOOL CALLBACK Janela( HWND w, LPARAM ){
		wchar_t t[256];
		if( !IsWindowVisible( w ) || GetWindowTextW( w, t, 256 ) <= 0 ) return TRUE;
		std::string s = Minusculo( t );
		for( const Ferramenta& f : JanelasProibidas() ){
			if( s.find( f.nome ) != std::string::npos ){
				DWORD pid = 0;
				GetWindowThreadProcessId( w, &pid );
				Ocorrencia( f.codigo, IdentidadeProcesso( pid ) + " janela: " + s.substr( 0, 22 ) );
				break;
			}
		}
		return TRUE;
	}

	// ------------------------------------------------------------------ depurador
	void ConferirDepurador(){
		if( IsDebuggerPresent() ){ Ocorrencia( COD_DEPURADOR, "peb" ); return; }
		BOOL remoto = FALSE;
		if( CheckRemoteDebuggerPresent( GetCurrentProcess(), &remoto ) && remoto ){ Ocorrencia( COD_DEPURADOR, "remoto" ); return; }
		using NtQIP = LONG( NTAPI* )( HANDLE, ULONG, PVOID, ULONG, PULONG );
		static NtQIP q = reinterpret_cast<NtQIP>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "NtQueryInformationProcess" ) );
		if( q == nullptr ) return;
		DWORD_PTR porta = 0;
		if( q( GetCurrentProcess(), 7 /*ProcessDebugPort*/, &porta, sizeof( porta ), nullptr ) == 0 && porta != 0 ){ Ocorrencia( COD_DEPURADOR, "porta" ); return; }
		HANDLE obj = nullptr;
		if( q( GetCurrentProcess(), 0x1E /*ProcessDebugObjectHandle*/, &obj, sizeof( obj ), nullptr ) == 0 && obj != nullptr ){ Ocorrencia( COD_DEPURADOR, "objeto" ); }
	}

	// ------------------------------------------------------------------ máquina virtual (só hipervisores de VM; Hyper-V/VBS do Windows não conta)
	void ConferirVirtual(){
		int r[4] = {};
		__cpuid( r, 1 );
		if( !( r[2] & ( 1 << 31 ) ) ) return;
		__cpuid( r, 0x40000000 );
		char v[13] = {};
		memcpy( v, &r[1], 4 ); memcpy( v + 4, &r[2], 4 ); memcpy( v + 8, &r[3], 4 );
		static const char* vms[] = { "VMwareVMware", "VBoxVBoxVBox", "KVMKVMKVM", "TCGTCGTCGTCG", "XenVMMXenVMM", "prl hyperv  ", " lrpepyh  vr" };
		for( const char* m : vms ) if( memcmp( v, m, 12 ) == 0 || strncmp( v, m, strlen( m ) ) == 0 ){ Ocorrencia( COD_VIRTUAL, v ); return; }
	}

	// ------------------------------------------------------------------ memória acessada por outro programa
	// Processos com um handle para o cliente que permite ler/escrever a memória dele (4RTools, Cheat Engine,
	// bots externos), achados na tabela de handles do sistema mesmo com o executável renomeado.
	struct HandleEx {
		PVOID Object;
		ULONG_PTR UniqueProcessId;
		ULONG_PTR HandleValue;
		ULONG GrantedAccess;
		USHORT CreatorBackTraceIndex;
		USHORT ObjectTypeIndex;
		ULONG HandleAttributes;
		ULONG Reserved;
	};
	struct HandlesEx {
		ULONG_PTR NumberOfHandles;
		ULONG_PTR Reserved;
		HandleEx Handles[1];
	};

	// caminho do executável do processo em minúsculas ("" = sem acesso)
	std::wstring CaminhoProcesso( DWORD pid ){
		HANDLE h = OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid );
		if( h == nullptr ) return L"";
		wchar_t p[MAX_PATH * 2];
		DWORD n = _countof( p );
		std::wstring r;
		if( QueryFullProcessImageNameW( h, 0, p, &n ) ) r.assign( p, n );
		CloseHandle( h );
		for( auto& c : r ) c = towlower( c );
		return r;
	}

	bool CaminhoPermitido( const std::wstring& c ); // definido com a lista das bibliotecas

	void ConferirAcessoMemoria(){
		using NtQSI = LONG( NTAPI* )( ULONG, PVOID, ULONG, PULONG );
		static NtQSI q = reinterpret_cast<NtQSI>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "NtQuerySystemInformation" ) );
		if( q == nullptr ) return;
		DWORD eu = GetCurrentProcessId();
		HANDLE proprio = OpenProcess( PROCESS_QUERY_LIMITED_INFORMATION, FALSE, eu );
		if( proprio == nullptr ) return;
		static std::vector<uint8_t> buf( 1 << 20 );
		LONG st;
		ULONG preciso = 0;
		while( ( st = q( 64 /*SystemExtendedHandleInformation*/, buf.data(), (ULONG)buf.size(), &preciso ) ) == (LONG)0xC0000004 && buf.size() < ( 64u << 20 ) ){
			buf.resize( buf.size() * 2 );
		}
		if( st != 0 ){ CloseHandle( proprio ); return; }
		auto* t = reinterpret_cast<HandlesEx*>( buf.data() );
		size_t n = (size_t)t->NumberOfHandles;
		size_t max = ( buf.size() - offsetof( HandlesEx, Handles ) ) / sizeof( HandleEx );
		if( n > max ) n = max;
		PVOID objeto = nullptr;
		for( size_t i = 0; i < n; i++ ){
			if( t->Handles[i].UniqueProcessId == eu && t->Handles[i].HandleValue == reinterpret_cast<ULONG_PTR>( proprio ) ){ objeto = t->Handles[i].Object; break; }
		}
		CloseHandle( proprio );
		if( objeto == nullptr ) return;
		constexpr ULONG MEMORIA = PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION;
		for( size_t i = 0; i < n; i++ ){
			const HandleEx& e = t->Handles[i];
			if( e.Object != objeto || e.UniqueProcessId == eu || e.UniqueProcessId <= 4 || !( e.GrantedAccess & MEMORIA ) ) continue;
			std::wstring caminho = CaminhoProcesso( (DWORD)e.UniqueProcessId );
			if( caminho.empty() || CaminhoPermitido( caminho ) ) continue; // processo protegido (sistema/antivírus) ou conhecido
			size_t barra = caminho.find_last_of( L'\\' );
			Ocorrencia( COD_MEMORIA, IdentidadeProcesso( (DWORD)e.UniqueProcessId ) + " " + Minusculo( caminho.c_str() + ( barra == std::wstring::npos ? 0 : barra + 1 ) ).substr( 0, 28 ) );
		}
	}

	// ------------------------------------------------------------------ entrada simulada (teclado/mouse por software)
	// Hooks de baixo nível: o Windows marca como "injetada" a entrada criada por SendInput/keybd_event/mouse_event.
	// Só conta com o jogo em primeiro plano. Programas que mandam mensagens direto à janela (PostMessage) não passam aqui.
	std::atomic<uint32_t> g_teclasSimuladas{ 0 }, g_cliquesSimulados{ 0 };

	bool JogoEmFoco(){
		DWORD pid = 0;
		GetWindowThreadProcessId( GetForegroundWindow(), &pid );
		return pid == GetCurrentProcessId();
	}

	LRESULT CALLBACK TecladoLL( int code, WPARAM wp, LPARAM lp ){
		if( code == HC_ACTION && ( reinterpret_cast<KBDLLHOOKSTRUCT*>( lp )->flags & LLKHF_INJECTED ) && ( wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN ) && JogoEmFoco() ){
			g_teclasSimuladas++;
		}
		return CallNextHookEx( nullptr, code, wp, lp );
	}

	LRESULT CALLBACK MouseLL( int code, WPARAM wp, LPARAM lp ){
		if( code == HC_ACTION && ( reinterpret_cast<MSLLHOOKSTRUCT*>( lp )->flags & LLMHF_INJECTED ) && ( wp == WM_LBUTTONDOWN || wp == WM_RBUTTONDOWN ) && JogoEmFoco() ){
			g_cliquesSimulados++;
		}
		return CallNextHookEx( nullptr, code, wp, lp );
	}

	DWORD WINAPI VigiaEntrada( LPVOID ){
		HHOOK k = SetWindowsHookExW( WH_KEYBOARD_LL, TecladoLL, GetModuleHandleW( nullptr ), 0 );
		HHOOK m = SetWindowsHookExW( WH_MOUSE_LL, MouseLL, GetModuleHandleW( nullptr ), 0 );
		if( k == nullptr && m == nullptr ) return 0;
		MSG msg;
		while( GetMessageW( &msg, nullptr, 0, 0 ) > 0 ){}
		return 0;
	}

	void ConferirEntrada(){
		constexpr uint32_t MINIMO = 5; // alguns eventos soltos não contam (atalhos de teclado do sistema, etc.)
		uint32_t t = g_teclasSimuladas.load(), c = g_cliquesSimulados.load();
		if( t >= MINIMO ) Ocorrencia( COD_ENTRADA, "teclado" );
		if( c >= MINIMO ) Ocorrencia( COD_ENTRADA, "mouse" );
	}

	// ------------------------------------------------------------------ bibliotecas carregadas
	// (g_pastaWindows e g_pastaCliente: declaradas antes da seção de sprites)
	std::set<std::wstring> g_dllsVistas;
	std::mutex g_dllLock;
	std::deque<std::wstring> g_dllsNovas;

	void AnotarDll( const std::wstring& caminho ){
		std::lock_guard<std::mutex> g( g_dllLock );
		g_dllsNovas.push_back( caminho );
	}

	// Pasta do Windows, pasta do cliente (launcher incluído) e programas comuns que injetam sobreposições
	// ou abrem o jogo (gravação, chat, placa de vídeo, periféricos, antivírus). c em minúsculas.
	bool CaminhoPermitido( const std::wstring& c ){
		if( c.compare( 0, g_pastaWindows.size(), g_pastaWindows ) == 0 || c.compare( 0, g_pastaCliente.size(), g_pastaCliente ) == 0 ) return true;
		static const std::vector<std::wstring> permitidos = { GW( L"\\discord" ), GW( L"\\steam" ), GW( L"\\nvidia" ), GW( L"\\amd\\" ), GW( L"\\radeon" ), GW( L"\\ati technologies" ),
			GW( L"\\obs-studio" ), GW( L"\\rivatuner" ), GW( L"\\msi afterburner" ), GW( L"\\overwolf" ), GW( L"\\medal" ), GW( L"\\razer" ), GW( L"\\logitech" ), GW( L"\\epic games" ),
			GW( L"\\windowsapps\\" ), GW( L"\\microsoft\\" ), GW( L"\\common files\\" ), GW( L"\\bandicam" ), GW( L"\\fraps" ), GW( L"\\action!" ), GW( L"\\geforce" ), GW( L"\\intel" ),
			GW( L"\\windows defender" ), GW( L"\\avast" ), GW( L"\\avg\\" ), GW( L"\\kaspersky" ), GW( L"\\eset\\" ), GW( L"\\bitdefender" ), GW( L"\\norton" ), GW( L"\\mcafee" ),
			GW( L"\\malwarebytes" ), GW( L"\\avira" ), GW( L"\\trend micro" ), GW( L"\\sophos" ), GW( L"\\webroot" ), GW( L"\\panda security" ),
			// módulos de segurança de bancos brasileiros (abrem todos os processos)
			GW( L"\\topaz ofd\\" ), GW( L"\\warsaw\\" ), GW( L"\\diebold" ), GW( L"\\gbplugin" ) };
		for( const std::wstring& p : permitidos ) if( c.find( p ) != std::wstring::npos ) return true;
		return false;
	}

	void ConferirDlls(){
		std::deque<std::wstring> novas;
		{
			std::lock_guard<std::mutex> g( g_dllLock );
			novas.swap( g_dllsNovas );
		}
		for( std::wstring c : novas ){
			for( auto& ch : c ) ch = towlower( ch );
			if( !g_dllsVistas.insert( c ).second ) continue;
			if( CaminhoPermitido( c ) ) continue;
			size_t barra = c.find_last_of( L'\\' );
			std::wstring nome = barra == std::wstring::npos ? c : c.substr( barra + 1 );
			Ocorrencia( COD_DLL, Minusculo( nome.c_str() ) );
		}
	}

	struct UnicodeStr { USHORT Length, MaximumLength; PWSTR Buffer; };
	struct DllNotificacao { ULONG Flags; const UnicodeStr* FullDllName; const UnicodeStr* BaseDllName; PVOID DllBase; ULONG SizeOfImage; };
	void CALLBACK AoCarregarDll( ULONG motivo, const DllNotificacao* d, PVOID ){
		if( motivo == 1 /*carregada*/ && d && d->FullDllName && d->FullDllName->Buffer ){
			AnotarDll( std::wstring( d->FullDllName->Buffer, d->FullDllName->Length / sizeof( wchar_t ) ) );
		}
	}

	void ListarDllsAtuais(){
		HANDLE snap = CreateToolhelp32Snapshot( TH32CS_SNAPMODULE, GetCurrentProcessId() );
		if( snap == INVALID_HANDLE_VALUE ) return;
		MODULEENTRY32W me = { sizeof( me ) };
		for( BOOL ok = Module32FirstW( snap, &me ); ok; ok = Module32NextW( snap, &me ) ) AnotarDll( me.szExePath );
		CloseHandle( snap );
	}

	// ------------------------------------------------------------------ splash (abertura do cliente)
	// Imagem em charselect\guardiao\splash.png (char.grf), lida no Install; sem ela não há splash.
	std::vector<unsigned char> g_splashPng;
	constexpr int SPLASH_L = 350, SPLASH_A = 306;      // mesmo tamanho da splash do LionShield
	constexpr DWORD SPLASH_ENTRA = 250, SPLASH_FICA = 2000, SPLASH_SAI = 400;
	constexpr int SPLASH_RAIO = 8;                     // cantos arredondados (tema do NexusRO)

	// PNG embutido -> pixels BGRA pré-multiplicados (o formato do UpdateLayeredWindow)
	bool DecodificarSplash( void* destino ){
		IWICImagingFactory* f = nullptr;
		IWICStream* st = nullptr;
		IWICBitmapDecoder* dec = nullptr;
		IWICBitmapFrameDecode* fr = nullptr;
		IWICFormatConverter* conv = nullptr;
		bool ok = SUCCEEDED( CoCreateInstance( CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS( &f ) ) )
			&& SUCCEEDED( f->CreateStream( &st ) )
			&& SUCCEEDED( st->InitializeFromMemory( g_splashPng.data(), (DWORD)g_splashPng.size() ) )
			&& SUCCEEDED( f->CreateDecoderFromStream( st, nullptr, WICDecodeMetadataCacheOnDemand, &dec ) )
			&& SUCCEEDED( dec->GetFrame( 0, &fr ) )
			&& SUCCEEDED( f->CreateFormatConverter( &conv ) )
			&& SUCCEEDED( conv->Initialize( fr, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom ) )
			&& SUCCEEDED( conv->CopyPixels( nullptr, SPLASH_L * 4, SPLASH_L * SPLASH_A * 4, static_cast<BYTE*>( destino ) ) );
		if( conv ) conv->Release();
		if( fr ) fr->Release();
		if( dec ) dec->Release();
		if( st ) st->Release();
		if( f ) f->Release();
		return ok;
	}

	DWORD WINAPI Splash( LPVOID ){
		HRESULT co = CoInitializeEx( nullptr, COINIT_APARTMENTTHREADED );
		WNDCLASSEXW wc = { sizeof( wc ) };
		wc.lpfnWndProc = DefWindowProcW;
		wc.hInstance = GetModuleHandleW( nullptr );
		wc.lpszClassName = L"CodexGuardiaoSplash";
		RegisterClassExW( &wc );
		RECT area;
		SystemParametersInfoW( SPI_GETWORKAREA, 0, &area, 0 );
		POINT pos = { area.left + ( area.right - area.left - SPLASH_L ) / 2, area.top + ( area.bottom - area.top - SPLASH_A ) / 2 };
		HWND w = CreateWindowExW( WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName, L"Guardião",
			WS_POPUP, pos.x, pos.y, SPLASH_L, SPLASH_A, nullptr, nullptr, wc.hInstance, nullptr );
		HDC tela = GetDC( nullptr );
		HDC mem = CreateCompatibleDC( tela );
		BITMAPINFO bi = {};
		bi.bmiHeader.biSize = sizeof( bi.bmiHeader );
		bi.bmiHeader.biWidth = SPLASH_L;
		bi.bmiHeader.biHeight = -SPLASH_A; // de cima para baixo
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		void* px = nullptr;
		HBITMAP bmp = CreateDIBSection( mem, &bi, DIB_RGB_COLORS, &px, nullptr, 0 );
		bool ok = w && bmp && DecodificarSplash( px );
		if( ok ){
			// cantos arredondados: fora do arco fica transparente
			auto* p = static_cast<uint32_t*>( px );
			for( int y = 0; y < SPLASH_A; y++ ){
				for( int x = 0; x < SPLASH_L; x++ ){
					int cx = x < SPLASH_RAIO ? SPLASH_RAIO - 1 : ( x >= SPLASH_L - SPLASH_RAIO ? SPLASH_L - SPLASH_RAIO : x );
					int cy = y < SPLASH_RAIO ? SPLASH_RAIO - 1 : ( y >= SPLASH_A - SPLASH_RAIO ? SPLASH_A - SPLASH_RAIO : y );
					int dx = x - cx, dy = y - cy;
					if( dx * dx + dy * dy > SPLASH_RAIO * SPLASH_RAIO ) p[y * SPLASH_L + x] = 0;
				}
			}
			HGDIOBJ antigo = SelectObject( mem, bmp );
			SIZE tam = { SPLASH_L, SPLASH_A };
			POINT zero = { 0, 0 };
			BLENDFUNCTION bf = { AC_SRC_OVER, 0, 0, AC_SRC_ALPHA };
			ShowWindow( w, SW_SHOWNOACTIVATE );
			DWORD ini = GetTickCount(), total = SPLASH_ENTRA + SPLASH_FICA + SPLASH_SAI;
			for( ;; ){
				DWORD t = GetTickCount() - ini;
				if( t >= total ) break;
				double a = t < SPLASH_ENTRA ? (double)t / SPLASH_ENTRA
					: t < SPLASH_ENTRA + SPLASH_FICA ? 1.0 : 1.0 - (double)( t - SPLASH_ENTRA - SPLASH_FICA ) / SPLASH_SAI;
				a = a * a * ( 3 - 2 * a ); // suave
				bf.SourceConstantAlpha = (BYTE)( a * 255 );
				UpdateLayeredWindow( w, tela, &pos, &tam, mem, &zero, 0, &bf, ULW_ALPHA );
				MSG m;
				while( PeekMessageW( &m, nullptr, 0, 0, PM_REMOVE ) ) DispatchMessageW( &m );
				Sleep( 15 );
			}
			SelectObject( mem, antigo );
		}else{
			logger::Write( "Guardiao: splash indisponivel" );
		}
		if( w ) DestroyWindow( w );
		if( bmp ) DeleteObject( bmp );
		DeleteDC( mem );
		ReleaseDC( nullptr, tela );
		UnregisterClassW( wc.lpszClassName, wc.hInstance );
		if( SUCCEEDED( co ) ) CoUninitialize();
		return 0;
	}

	// ------------------------------------------------------------------ thread do Guardião
	DWORD WINAPI Vigia( LPVOID ){
		CalcularHwid();
		ListarDllsAtuais();
		ConferirVirtual();
		ConferirAmbiente();
		DWORD ciclo = 0;
		for( ;; ){
			ConferirDepurador();
			ConferirDlls();
			if( ciclo % 3 == 0 ){
				ConferirThor();
				ConferirProcessos();
				EnumWindows( Janela, 0 );
				ConferirAcessoMemoria();
			}
			ConferirEntrada();
			if( ciclo >= 2 && ciclo % 2 == 0 ) ConferirIntegridade(); // referência após ~10 s
			{
				std::lock_guard<std::mutex> g( g_lock );
				if( g_mapNonce != 0 && GetTickCount() - g_ultimoPulso >= PULSO_MS ) EnfileirarPulso();
				EnfileirarArquivos(); // se os hashes ficaram prontos depois do desafio do mapa
			}
			ciclo++;
			Sleep( 5000 );
		}
	}
}

bool guardiao::Install( HINSTANCE self ){
	bool temChave = false;
	for( int i = 0; i < 32; i++ ) temChave |= g_chave.chave[i] != 0;
	if( !temChave ){
		logger::Write( "Guardiao: sem chave gravada no guardiao.dll (use tools/guardiao_chave.py); protecao desligada" );
		return false;
	}
	wchar_t p[MAX_PATH];
	GetWindowsDirectoryW( p, MAX_PATH );
	g_pastaWindows = p;
	GetModuleFileNameW( nullptr, p, MAX_PATH );
	g_pastaCliente = p;
	g_pastaCliente.erase( g_pastaCliente.find_last_of( L'\\' ) + 1 );
	for( auto& c : g_pastaWindows ) c = towlower( c );
	for( auto& c : g_pastaCliente ) c = towlower( c );
	g_pastaWindows += L"\\";

	g_filtroAnterior = SetUnhandledExceptionFilter( FiltroCrash );
	PrepararIntegridade( self );
	DesviarVirtualProtect( GetModuleHandleW( nullptr ) ); // o framework (embutido no exe) usa a tabela de importação do executável

	using Registrar = LONG( NTAPI* )( ULONG, PVOID, PVOID, PVOID* );
	auto reg = reinterpret_cast<Registrar>( GetProcAddress( GetModuleHandleW( L"ntdll.dll" ), "LdrRegisterDllNotification" ) );
	static PVOID cookie = nullptr;
	if( reg ) reg( 0, reinterpret_cast<PVOID>( &AoCarregarDll ), nullptr, &cookie );

	g_ativo = true;
	HANDLE t = CreateThread( nullptr, 0, Vigia, nullptr, 0, nullptr );
	if( t ) CloseHandle( t );
	t = CreateThread( nullptr, 0, VigiaEntrada, nullptr, 0, nullptr );
	if( t ) CloseHandle( t );
	t = CreateThread( nullptr, 0, ThreadArquivos, nullptr, 0, nullptr ); // hashes dos arquivos do jogo, em segundo plano
	if( t ) CloseHandle( t );
	t = CreateThread( nullptr, 0, ThreadSprites, nullptr, 0, nullptr ); // sprites das classes e cursor
	if( t ) CloseHandle( t );
	if( vfs::Read( L"guardiao\\splash.png", g_splashPng ) && !g_splashPng.empty() ){
		t = CreateThread( nullptr, 0, Splash, nullptr, 0, nullptr ); // não espera: o jogo carrega junto
		if( t ) CloseHandle( t );
	}else{
		logger::Write( "Guardiao: sem guardiao\\splash.png; abertura sem splash" );
	}
	logger::Write( "Guardiao: ativo" );
	return true;
}

bool guardiao::Ativo(){
	return g_ativo;
}

void guardiao::OnConexao( uintptr_t s, bool nova ){
	if( !g_ativo ) return;
	{
		std::lock_guard<std::mutex> g( g_fluxoLock );
		g_fluxos.erase( s );
	}
	if( !nova ) return;
	std::lock_guard<std::mutex> g( g_lock );
	g_mapNonce = 0; // nova conexão: só pulsa depois de um novo desafio do map-server
	g_pulsoPendente = false;
	g_pulsoEnviado = false;
	g_cifrarSolicitado = false;
	g_cifraAtiva = false;
	g_arqNonce = 0;
	g_saida.clear();
	g_ocorrFila.clear();
	g_enviados = 0;
}

int guardiao::EntregarPendente( uintptr_t s, char* buf, int cap ){
	if( !g_ativo ) return 0;
	std::lock_guard<std::mutex> g( g_fluxoLock );
	auto it = g_fluxos.find( s );
	if( it == g_fluxos.end() || it->second.entregar.empty() ) return 0;
	std::string& e = it->second.entregar;
	int n = (int)( e.size() < (size_t)cap ? e.size() : (size_t)cap );
	memcpy( buf, e.data(), n );
	e.erase( 0, n );
	return n;
}

int guardiao::Retido( uintptr_t s ){
	if( !g_ativo ) return 0;
	std::lock_guard<std::mutex> g( g_fluxoLock );
	auto it = g_fluxos.find( s );
	return it == g_fluxos.end() ? 0 : (int)it->second.retido.size();
}

int guardiao::FiltrarRecv( uintptr_t s, char* buf, int r, int cap ){
	if( !g_ativo || r <= 0 ) return r;
	std::vector<std::pair<uint16_t, std::string>> nossos;
	std::string out;
	{
		std::lock_guard<std::mutex> g( g_fluxoLock );
		Fluxo& f = g_fluxos[s];
		std::string in = f.retido;
		in.append( buf, r );
		f.retido.clear();
		size_t p = 0;
		while( p < in.size() ){
			size_t resta = in.size() - p;
			if( f.cru ){ out.append( in, p, resta ); p = in.size(); break; }
			if( f.restante > 0 ){
				size_t n = resta < f.restante ? resta : f.restante;
				out.append( in, p, n );
				p += n; f.restante -= (uint32_t)n;
				continue;
			}
			const uint8_t* b = reinterpret_cast<const uint8_t*>( in.data() ) + p;
			if( resta < 2 ){ // id partido: o resto do pacote ainda vai chegar, segura até lá
				f.retido.assign( in, p, resta );
				p = in.size();
				break;
			}
			uint16_t id = Le16( b );
			if( id == PKT_CIFRA_SAIDA ){ // servidor -> cliente: embrulho cifrado; o jogo recebe o conteúdo já decifrado
				if( resta < 4 ){ f.retido.assign( in, p, resta ); p = in.size(); break; }
				uint16_t len = Le16( b + 2 );
				if( len < 6 ){ f.cru = true; continue; }
				if( resta < len ){ f.retido.assign( in, p, resta ); p = in.size(); break; }
				if( g_cifraAtiva ){
					std::string corpo( in, p + 4, len - 4 );
					{
						std::lock_guard<std::mutex> c( g_criptoLock );
						g_s2c.Xor( reinterpret_cast<uint8_t*>( &corpo[0] ), corpo.size() );
					}
					out.append( corpo );
				}
				p += len;
				f.primeiro = false;
				continue;
			}
			if( EhNosso( id ) ){
				if( resta < 4 ){ f.retido.assign( in, p, resta ); p = in.size(); break; }
				uint16_t len = Le16( b + 2 );
				if( len < 8 || len > 256 ){ f.cru = true; continue; }
				if( resta < len ){ f.retido.assign( in, p, resta ); p = in.size(); break; }
				nossos.emplace_back( id, std::string( reinterpret_cast<const char*>( b ), len ) );
				p += len;
				f.primeiro = false;
				continue;
			}
			int tam = game::PacketLen( id );
			if( f.primeiro ){
				f.primeiro = false;
				if( tam == 0 ){ // char-server: 4 bytes do AID antes do primeiro pacote
					if( resta < 4 ){ f.retido.assign( in, p, resta ); f.primeiro = true; p = in.size(); break; }
					out.append( in, p, 4 );
					p += 4;
					continue;
				}
			}
			if( tam == 0 ){
				f.cru = true;
				logger::Write( "Guardiao: pacote %04X desconhecido; filtro desta conexao parado", id );
				continue;
			}
			if( tam < 0 ){
				if( resta < 4 ){ f.retido.assign( in, p, resta ); p = in.size(); break; }
				tam = Le16( b + 2 );
				if( tam < 4 ){ f.cru = true; continue; }
			}
			f.restante = (uint32_t)tam;
		}
		if( (int)out.size() > cap ){
			f.entregar.append( out, cap, std::string::npos );
			out.resize( cap );
		}
	}
	for( auto& n : nossos ) Tratar( n.first, reinterpret_cast<const uint8_t*>( n.second.data() ), n.second.size() );
	memcpy( buf, out.data(), out.size() );
	return (int)out.size();
}

bool guardiao::EmbrulharEnvio( int len, const void* buf, uint8_t* saida, size_t cap, int& len_saida ){
	if( buf != nullptr && len >= 2 ) RegistrarPacote( Le16( static_cast<const uint8_t*>( buf ) ), len );
	if( !g_cifraAtiva || buf == nullptr || len < 2 || (size_t)len + 4 > cap ) return false;
	uint16_t id = Le16( static_cast<const uint8_t*>( buf ) );
	// os pacotes do próprio Guardião vão sem embrulho (são assinados)
	if( id == PKT_LOGIN_PROVA || id == PKT_MAP_PULSO || id == PKT_MAP_OCORRENCIA || id == PKT_MAP_ARQUIVOS || id == PKT_MAP_ARQ_PARTE ) return false;
	saida[0] = (uint8_t)PKT_CIFRA_ENTRADA; saida[1] = (uint8_t)( PKT_CIFRA_ENTRADA >> 8 );
	saida[2] = (uint8_t)( len + 4 ); saida[3] = (uint8_t)( ( len + 4 ) >> 8 );
	memcpy( saida + 4, buf, len );
	{
		std::lock_guard<std::mutex> c( g_criptoLock );
		g_c2s.Xor( saida + 4, len );
	}
	len_saida = len + 4;
	return true;
}

void guardiao::ContarEnvio( int len ){
	if( len > 0 ) g_enviados += (uint32_t)len;
}

void guardiao::PermitirDestino( uint32_t ipRede, uint16_t porta ){
	if( g_ativo ) AnotarDestino( ipRede, porta );
}

void guardiao::OnPacket( uint16_t id, const uint8_t* b, size_t len ){
	if( !g_ativo ) return;
	// 0071/0AC5 (HC_NOTIFY_ZONESVR) e 0092/0AC7 (troca de map-server): ip.L em +22, porta.W em +26, nome do host (0AC5/0AC7) em +28
	if( ( id == 0x0071 || id == 0x0AC5 || id == 0x0092 || id == 0x0AC7 ) && len >= 28 ){
		uint32_t ip = Le32( b + 22 );
		uint16_t porta = Le16( b + 26 );
		if( ip != 0 ) AnotarDestino( ip, porta );
		else if( len >= 28 + 128 ){
			std::string host( reinterpret_cast<const char*>( b + 28 ), strnlen( reinterpret_cast<const char*>( b + 28 ), 128 ) );
			for( uint32_t r : ResolverNome( host ) ) AnotarDestino( r, porta );
		}
	}
}

void guardiao::VerificarDestino( const void* sa, int len ){
	if( !g_ativo || sa == nullptr || len < 8 ) return;
	const uint8_t* b = static_cast<const uint8_t*>( sa );
	if( Le16( b ) != AF_INET ) return;
	uint16_t porta = (uint16_t)( ( b[2] << 8 ) | b[3] );
	uint32_t ip = Le32( b + 4 );
	if( !g_destInfoLido ){ // na primeira conexão: a rede do jogo já foi iniciada (nomes podem ser resolvidos)
		g_destInfoLido = true;
		wchar_t exe[MAX_PATH];
		GetModuleFileNameW( nullptr, exe, MAX_PATH );
		std::wstring raiz = exe;
		raiz.erase( raiz.find_last_of( L'\\' ) + 1 );
		LerClientinfo( raiz + L"data\\clientinfo.xml" );
		LerClientinfo( raiz + L"data\\sclientinfo.xml" );
		std::lock_guard<std::mutex> g( g_destLock );
		if( g_destinos.empty() ) g_destinos.push_back( { ip, porta } ); // sem clientinfo no disco: a primeira conexão é o login
	}
	{
		std::lock_guard<std::mutex> g( g_destLock );
		for( const Destino& d : g_destinos ) if( d.ip == ip && d.porta == porta ) return;
	}
	char det[48];
	sprintf_s( det, "%u.%u.%u.%u:%u", b[4], b[5], b[6], b[7], (unsigned)porta );
	Ocorrencia( COD_DESTINO, det );
}

void guardiao::Poll(){
	if( !g_ativo ) return;
	// tudo sob a trava: a sequência (seq) sai na mesma ordem em que foi numerada
	std::lock_guard<std::mutex> g( g_lock );
	auto enviar = []( const std::vector<uint8_t>& p ){
		if( !game::SendPacket( p.data(), (int)p.size() ) ) logger::Write( "Guardiao: envio do pacote %04X falhou", Le16( p.data() ) );
	};
	// no máximo 6 por quadro: o relatório dos arquivos tem dezenas de partes e a fila do cliente não deve encher
	// o pulso sempre vai primeiro: o servidor só aceita ocorrências detalhadas depois do primeiro pulso válido
	if( g_pulsoPendente && g_mapNonce != 0 ){
		g_pulsoPendente = false;
		enviar( MontarPulso() );
		g_pulsoEnviado = true;
		static bool versaoEnviada = false;
		if( !versaoEnviada ){ versaoEnviada = true; g_ocorrFila.emplace_back( COD_INFO_VERSAO, GUARDIAO_VERSAO ); }
		// a partir daqui os pacotes do jogo saem embrulhados e cifrados (ver EmbrulharEnvio)
		if( g_cifrarSolicitado && !g_cifraAtiva ) AtivarCifra();
	}
	for( int n = 0; n < 6 && g_mapNonce != 0 && !g_ocorrFila.empty(); n++ ){
		enviar( MontarOcorrencia( g_ocorrFila.front().first, g_ocorrFila.front().second ) );
		g_ocorrFila.pop_front();
	}
	for( int n = 0; n < 6 && !g_saida.empty(); n++ ){
		enviar( g_saida.front() );
		g_saida.pop_front();
	}
}

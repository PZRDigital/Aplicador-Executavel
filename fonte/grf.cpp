#include "grf.hpp"

#include <windows.h>
#include <cstring>
#include <map>

#include "../CharSelectPanorama/src/miniz.h"

namespace {
	struct Item {
		std::string nome; // como está na GRF (cp949)
		unsigned comp = 0, alinhado = 0, real = 0, ofs = 0;
		unsigned char flags = 0;
	};
	typedef std::map<std::string, Item> Lista; // chave: nome em minúsculas

	struct Arquivo {
		HANDLE h = INVALID_HANDLE_VALUE;
		~Arquivo(){ if( h != INVALID_HANDLE_VALUE ) CloseHandle( h ); }
		bool Abrir( const std::wstring& p, bool gravar ){
			h = CreateFileW( p.c_str(), gravar ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ, gravar ? 0 : FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr );
			return h != INVALID_HANDLE_VALUE;
		}
		bool Ir( unsigned long long pos ){ LARGE_INTEGER li; li.QuadPart = (LONGLONG)pos; return SetFilePointerEx( h, li, nullptr, FILE_BEGIN ) != 0; }
		bool Ler( unsigned long long pos, void* b, unsigned n ){ DWORD l = 0; return Ir( pos ) && ReadFile( h, b, n, &l, nullptr ) && l == n; }
		bool Gravar( unsigned long long pos, const void* b, unsigned n ){ DWORD l = 0; return Ir( pos ) && WriteFile( h, b, n, &l, nullptr ) && l == n; }
		unsigned long long Tamanho(){ LARGE_INTEGER li = {}; GetFileSizeEx( h, &li ); return (unsigned long long)li.QuadPart; }
	};

	// minúsculas só nas letras ASCII (o segundo byte de um caractere coreano não é letra)
	std::string Chave( const std::string& s ){
		std::string r = s;
		for( size_t i = 0; i < r.size(); i++ ){
			if( (unsigned char)r[i] >= 0x81 ){ i++; continue; }
			if( r[i] == '/' ) r[i] = '\\';
			else if( r[i] >= 'A' && r[i] <= 'Z' ) r[i] = (char)( r[i] + 32 );
		}
		return r;
	}

	bool LerLista( Arquivo& a, Lista& l ){
		unsigned char h[46];
		if( !a.Ler( 0, h, 46 ) || memcmp( h, "Master of Magic", 16 ) != 0 ) return false;
		unsigned v[4], t[2];
		memcpy( v, h + 30, 16 );
		const unsigned long long tam = a.Tamanho();
		if( v[3] != 0x200 || !a.Ler( 46ull + v[0], t, 8 ) || 46ull + v[0] + 8 + t[0] > tam || t[1] > 0x10000000 ) return false;
		std::vector<unsigned char> z( t[0] ), d( t[1] );
		mz_ulong n = t[1];
		if( !a.Ler( 46ull + v[0] + 8, z.data(), t[0] ) || uncompress( d.data(), &n, z.data(), t[0] ) != MZ_OK || n != t[1] ) return false;
		for( size_t p = 0; p < n; ){
			Item it;
			size_t k = strnlen( reinterpret_cast<const char*>( &d[p] ), n - p );
			if( p + k + 1 + 17 > n ) return false;
			it.nome.assign( reinterpret_cast<const char*>( &d[p] ), k );
			p += k + 1;
			memcpy( &it.comp, &d[p], 4 ); memcpy( &it.alinhado, &d[p + 4], 4 ); memcpy( &it.real, &d[p + 8], 4 );
			it.flags = d[p + 12];
			memcpy( &it.ofs, &d[p + 13], 4 );
			p += 17;
			if( ( it.flags & 1 ) && ( it.alinhado < it.comp || 46ull + it.ofs + it.alinhado > tam ) ) return false;
			l[Chave( it.nome )] = it;
		}
		return !l.empty();
	}
}

bool grf::Livre( const std::wstring& destino ){
	Arquivo a;
	return a.Abrir( destino, true );
}

grf::Resultado grf::Inserir( const std::wstring& destino, const std::vector<Origem>& origens ){
	Resultado r;
	Arquivo d;
	Lista ld;
	if( !d.Abrir( destino, true ) ){ r.mensagem = L"não foi possível abrir para gravar (o jogo está aberto?)"; return r; }
	if( !LerLista( d, ld ) ){ r.mensagem = L"o arquivo não é uma GRF 0x200 válida"; return r; }
	unsigned long long fim = d.Tamanho();
	const unsigned long long LIMITE = 0x7FFFFFFFull;
	std::vector<unsigned char> a, b;
	for( const Origem& o : origens ){
		Arquivo f;
		Lista lo;
		const std::wstring nome = o.caminho.substr( o.caminho.find_last_of( L'\\' ) + 1 );
		if( !f.Abrir( o.caminho, false ) || !LerLista( f, lo ) ){ r.mensagem = L"não foi possível ler a " + nome; return r; }
		if( !o.espelhar.empty() ){
			for( auto it = ld.begin(); it != ld.end(); ){
				if( it->first.compare( 0, o.espelhar.size(), o.espelhar ) == 0 && !lo.count( it->first ) ){ it = ld.erase( it ); r.retirados++; }
				else ++it;
			}
		}
		for( const auto& kv : lo ){
			const Item& n = kv.second;
			if( !( n.flags & 1 ) ) continue; // pasta
			a.resize( n.alinhado );
			if( n.alinhado && !f.Ler( 46ull + n.ofs, a.data(), n.alinhado ) ){ r.mensagem = L"erro ao ler a " + nome; return r; }
			auto it = ld.find( kv.first );
			if( it != ld.end() && it->second.comp == n.comp && it->second.alinhado == n.alinhado && it->second.real == n.real && it->second.flags == n.flags ){
				b.resize( n.alinhado );
				if( n.alinhado && !d.Ler( 46ull + it->second.ofs, b.data(), n.alinhado ) ){ r.mensagem = L"erro ao ler o destino"; return r; }
				if( a == b ){ r.iguais++; continue; }
			}
			if( fim + n.alinhado > LIMITE ){ r.mensagem = L"a GRF passaria de 2 GB"; return r; }
			if( n.alinhado && !d.Gravar( fim, a.data(), n.alinhado ) ){ r.mensagem = L"erro ao gravar (disco cheio?)"; return r; }
			Item novo = n;
			novo.ofs = (unsigned)( fim - 46 );
			if( it != ld.end() ){ novo.nome = it->second.nome; it->second = novo; r.trocados++; }
			else{ ld[kv.first] = novo; r.novos++; }
			fim += n.alinhado;
		}
	}
	if( r.novos + r.trocados + r.retirados == 0 ){ r.ok = true; return r; }

	std::vector<unsigned char> t;
	for( const auto& kv : ld ){
		const Item& n = kv.second;
		t.insert( t.end(), n.nome.begin(), n.nome.end() );
		t.push_back( 0 );
		const unsigned v[3] = { n.comp, n.alinhado, n.real };
		const unsigned char* p = reinterpret_cast<const unsigned char*>( v );
		t.insert( t.end(), p, p + 12 );
		t.push_back( n.flags );
		p = reinterpret_cast<const unsigned char*>( &n.ofs );
		t.insert( t.end(), p, p + 4 );
	}
	mz_ulong nz = compressBound( (mz_ulong)t.size() );
	std::vector<unsigned char> z( nz + 8 );
	if( compress( z.data() + 8, &nz, t.data(), (mz_ulong)t.size() ) != MZ_OK ){ r.mensagem = L"erro ao montar a lista de arquivos"; return r; }
	const unsigned tam[2] = { (unsigned)nz, (unsigned)t.size() };
	memcpy( z.data(), tam, 8 );
	if( fim + nz + 8 > LIMITE ){ r.mensagem = L"a GRF passaria de 2 GB"; return r; }
	if( !d.Gravar( fim, z.data(), (unsigned)nz + 8 ) || !FlushFileBuffers( d.h ) ){ r.mensagem = L"erro ao gravar (disco cheio?)"; return r; }
	const unsigned cab[3] = { (unsigned)( fim - 46 ), 0, (unsigned)ld.size() + 7 };
	if( !d.Gravar( 30, cab, 12 ) || !FlushFileBuffers( d.h ) ){ r.mensagem = L"erro ao gravar o cabeçalho"; return r; }
	r.ok = true;
	return r;
}

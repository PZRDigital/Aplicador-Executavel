#pragma once

#include <string>
#include <vector>

// Embute a interface (DLL compilada) num NexusRO.exe gerado pelo WARP.
// Mesma lógica de CharSelectPanorama/tools/embutir.py.
namespace embutir {
	struct Resultado {
		bool ok = false;
		std::wstring mensagem;            // erro ou resumo
		std::vector<std::wstring> log;    // passos
	};

	// Alterações (iguais a config::Feature da interface)
	enum : unsigned { LOGIN = 1, SELECAO = 2, CRIACAO = 4, CHAVE = 8, COMBATE = 16, FADE = 32, STATUS = 64, ITEM = 128, SKIN = 256, EQUIP = 512, INVENTARIO = 1024, HABILIDADES = 2048, MENU = 4096, QUESTS = 8192, POKEDEX = 16384, LGP = 32768, GUARDIAO = 65536 /* sempre gravado: o jogo exige o guardiao.dll */, TODAS = 0x1FEFF };

	// exe: bytes do executável (entrada); dll: bytes da interface; saida: executável final
	Resultado Aplicar( const std::vector<unsigned char>& exe, const std::vector<unsigned char>& dll, unsigned alteracoes,
		std::vector<unsigned char>& saida );

	// Sprites HD (SpritesHD/hdspr.cpp): código na seção .hdspr, sempre a última, e desvios no desenho dos sprites.
	// Devolve false (com o motivo) sem mexer no executável se ele não tiver o código esperado.
	bool AplicarSprites( std::vector<unsigned char>& exe, const std::vector<unsigned char>& dll, std::wstring& motivo );
	// Tira a correção, se houver (necessário antes de reaplicar a interface). false = não dá para tirar.
	bool RetirarSprites( std::vector<unsigned char>& exe, std::wstring& motivo );
}

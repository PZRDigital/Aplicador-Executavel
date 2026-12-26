#pragma once

#include <string>
#include <vector>

// Insere GRFs da interface (char.grf, nexus_hexed.grf) numa GRF que já existe (nexus_custom.grf).
namespace grf {
	struct Origem {
		std::wstring caminho;
		std::string espelhar; // pasta que é só desta origem: o que não existir mais nela sai do destino ("" = só acrescenta/substitui)
	};
	struct Resultado {
		bool ok = false;
		std::wstring mensagem; // erro
		int novos = 0, trocados = 0, iguais = 0, retirados = 0;
	};

	// true se o arquivo pode ser alterado agora (não está aberto pelo jogo)
	bool Livre( const std::wstring& destino );

	// Acrescenta no fim do arquivo só o que mudou e, por último, aponta o cabeçalho para a lista nova:
	// se algo falhar no meio, a GRF continua como estava.
	Resultado Inserir( const std::wstring& destino, const std::vector<Origem>& origens );
}

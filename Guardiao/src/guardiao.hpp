#pragma once

#include <cstddef>
#include <cstdint>
#include <windows.h>

// Guardião: proteção do cliente NexusRO (lado do servidor em Emulador/src/common/guardiao.hpp).
//
// - Login: responde ao desafio 0x0C40 com a prova 0x0C41 (HWID + HMAC-SHA256 com a chave).
// - Mapa: responde ao desafio 0x0C42 e manda o pulso 0x0C43 a cada 10 s (com as ocorrências
//   ativas); cada ocorrência nova também vai detalhada no 0x0C44.
// - Ocorrências: depurador, ferramentas de trapaça/automação/análise abertas, código do
//   executável alterado na memória, biblioteca desconhecida carregada e máquina virtual.
//   O servidor decide quem cai (conf/guardiao.conf, "expulsar").
// Na abertura mostra a splash do Guardião (charselect\\guardiao\\splash.png na char.grf, 350x306, ~2,6 s,
// numa thread própria: não atrasa o jogo).
// A chave vem do Aplicador (marcador CODEX_GUARD1).
namespace guardiao {
	// No início do DllMain, antes dos outros desvios (acompanha os VirtualProtect do próprio framework).
	bool Install( HINSTANCE self );
	bool Ativo();

	// Hook de recv do cliente: retira os pacotes do Guardião do fluxo. Devolve quantos bytes ficam
	// em buf para o cliente (0 = nada agora). cap = tamanho do buffer do cliente.
	int FiltrarRecv( uintptr_t s, char* buf, int r, int cap );
	// Bytes segurados no começo de um pacote ainda incompleto: o recv deve ler até cap - Retido()
	// para o resultado filtrado caber no buffer do cliente.
	int Retido( uintptr_t s );
	// Bytes já filtrados esperando entrega (buffer do cliente estava cheio). >0 = entregou sem ler a rede.
	int EntregarPendente( uintptr_t s, char* buf, int cap );
	// connect (nova = true: a sessão do mapa recomeça) ou fechamento do socket
	void OnConexao( uintptr_t s, bool nova );

	// A cada quadro (thread principal): envia o que estiver na fila pelo SendPacket do cliente.
	void Poll();
	// Destinos permitidos: o servidor anunciou este ip (ordem de rede, como no sockaddr_in) e porta?
	void PermitirDestino( uint32_t ipRede, uint16_t porta );
	// Cada pacote recebido do servidor (game::Handle): anota os map-servers anunciados
	void OnPacket( uint16_t id, const uint8_t* data, size_t len );
	// connect() do jogo: conferir o destino (nunca bloqueia; relata a ocorrência 10 ao servidor)
	void VerificarDestino( const void* sockaddr, int len );
	// Cifra dos pacotes do jogo (ver o desvio do SendPacket em game.cpp). Se a cifra está ativa e o pacote não é do próprio
	// Guardião, escreve em "saida" o embrulho 0x0C50 (4 bytes + o pacote cifrado) e devolve true; "len_saida" = tamanho final.
	bool EmbrulharEnvio( int len, const void* buf, uint8_t* saida, size_t cap, int& len_saida );
	// Pacote que o SendPacket do cliente vai mandar de fato (desvio em game.cpp): soma no total do pulso.
	void ContarEnvio( int len );
}

"""Gera o patch de WARP NexusWindowsHexed.qjs a partir de skillwnd.dll (compilada por build.cmd).

Uso: python3 gerar_patch.py <skillwnd.dll> <saida .qjs> [exe original do WARP]
O bloco (seção .text, base 0x10000000 + 0x1000) vai com a lista de relocações; o patch aloca espaço no exe
(Exe.Allocate), soma o delta nos campos relocados, monta os trampolins das rotinas nativas e grava os desvios (JMP).
Para uma nova janela: acrescente as entradas em SITES / TRAMPS / BYTES abaixo.
"""
import struct, sys

BASE_TEXT = 0x10001000
ORIG_EXE = '/mnt/d/Servidor Ragnarok/Sistemas/WARP E HEXED CUSTOM/2025-06-04_Ragexe_1748494356_clientinfo.xml/2025-06-04_Ragexe_1748494356_clientinfo.xml.exe'

# (endereço no cliente, assinatura esperada, símbolo do bloco): grava JMP para o símbolo
SITES = [
    (0x973050, "55 8B EC 6A FF 68", 'SkillDraw'),                       # Alt+S: OnDraw
    (0x9711A0, "55 8B EC 53 56 8B 75 0C", 'SkillHit'),                  # Alt+S: teste de acerto da linha
    (0x971DF0, "55 8B EC 83 3D B4 31 5D 01 00", 'SkillInList'),         # Alt+S: ponto na lista (+ clique das abas)
    (0x9742DC, "8B 4D F4 64 89 0D 00 00 00 00 59 5F", 'SkillButtonsStub'),  # Alt+S: fim do posicionamento dos botões
    (0x941E80, "55 8B EC 6A FF 68 E5 84 EA 00", 'InvDraw'),             # Alt+E: OnDraw
    (0x934F10, "55 8B EC 6A FF 68 7E 6C EA 00", 'InvItemAt'),           # Alt+E: item no ponto
    (0x9349E0, "55 8B EC 6A FF 68 7E 6B EA 00", 'InvItemAt2'),          # Alt+E: item no ponto (2)
    (0x9347D0, "55 8B EC 51 8B 55 08", 'InvIndexAt'),                   # Alt+E: índice no ponto (+ clique das abas)
    (0x948588, "8D 46 D8 8B CF", 'InvTipStub'),                         # Alt+E: posição da dica do item
    # armazém
    (0x941810, "55 8B EC 6A FF 68 95 84 EA 00", 'StDraw'),
    (0x934DD0, "55 8B EC 6A FF 68 3E 6C EA 00", 'StItemAt'),
    (0x948388, "8D 46 D8 8B CF", 'StTipStub'),
    # carrinho (Alt+W): o clique é o 0x9349E0 do inventário (MapPoint pela vtable)
    (0x9436F0, "55 8B EC 6A FF 68 45 86 EA 00", 'CartDraw'),
    (0x949078, "8D 46 D8 8B CF", 'CartTipStub'),
    # pesquisa do armazém e janela dos ícones de filtro (mesma lista)
    (0x941270, "55 8B EC 6A FF 68 FD 83 EA 00", 'SearchDraw'),
    (0x934B50, "55 8B EC 6A FF 68 BE 6B EA 00", 'SrItemAt'),
    (0x947F88, "8D 46 D8 8B CF", 'SearchTipStub'),
    (0x941540, "55 8B EC 6A FF 68 3D 84 EA 00", 'SearchDraw'),
    (0x934C90, "55 8B EC 6A FF 68 FE 6B EA 00", 'FiItemAt'),
    (0x948188, "8D 46 D8 8B CF", 'FilterTipStub'),
    # Pokedex (Alt+J): stub depois do recv do laco de rede do cliente (pacotes #pdx: da arena)
    (0xBFC0A7, "8D 8D FC F7 FF FF", 'PdxRecvStub', 'jmp6'),
]
# entradas de vtable (dados): (endereco da entrada, valor original em bytes, simbolo do bloco); so a classe da janela muda
VTS = [
    (0x1010A40, "20 F1 87 00", 'PdxDraw'),   # UIPetInfoWnd: OnDraw
    (0x1010A54, "60 F9 87 00", 'PdxLBtn'),   # UIPetInfoWnd: OnLBtnDown
    (0x1010A94, "A0 5D A0 00", 'PdxFrame'),  # UIPetInfoWnd: atualização por quadro (repinta o pet animado)
    (0x1029D80, "20 28 A0 00", 'QuestDraw'), # CUIRenewQuestUI (Alt+U): OnDraw
    (0x1029D94, "60 F9 87 00", 'QuestLBtn'), # CUIRenewQuestUI: OnLBtnDown
]
# Alt+Q (janela Personagem): só entra com --equip (a DLL precisa estar sem a opção "Equipamentos")
# kind: jmp = E9 rel32; call = E8 rel32; jmp6 = E9 rel32 + 90 (instrução original de 6 bytes)
SITES_EQUIP = [
    (0x8AF8F9, "E8 F2 68 15 00", 'EquipDraw', 'call'),                     # OnDraw da UIEquipWnd: chamada do fundo
    (0x8AF8FE, "68 B8 E7 FA 00", 'EquipAfterStub', 'jmp'),                 # depois do fundo: personagem ou conteúdo das abas
    (0x89B220, "55 8B EC 6A FF 68", 'SlotAtIcon', 'jmp'),                  # encaixe sob (x, y): só o ícone
    (0x89BA30, "55 8B EC 6A FF 68", 'SlotAtWide', 'jmp'),                  # encaixe sob (x, y): ícone + nome
    (0x8B646F, "81 FB AA 00 00 00", 'EquipTipStub', 'jmp6'),               # posição da dica do nome
]
BYTES_EQUIP = [(0x8A26B4, "6A 3C", 1, 72)]                                 # opções de direção do dano: 60 -> 72 px
# FF 35 <endereço do símbolo>: push [g_feetY] no lugar de "push 95h; inc eax" (pés do personagem na janela)
ABS_EQUIP = [(0x8AFC51, "68 95 00 00 00 40 50 56", 'g_feetY')]

# trampolins (slot de 16 bytes em g_tramp): início da rotina nativa copiado + jmp de volta
TRAMPS = [(0, 0x934F10, 5), (1, 0x9349E0, 5), (2, 0x9347D0, 7), (3, 0x934DD0, 5), (4, 0x934B50, 5), (5, 0x934C90, 5)]
# bytes soltos: (endereço da instrução, assinatura, deslocamento, novo valor)
BYTES = [
    (0x9460C6, "83 FE 11", 2, 36),  # apertar no título inteiro (acima das abas) arrasta
    (0x9450D3, "83 FF 11", 2, 0),   # clique duplo no título não minimiza mais
    (0x945F96, "83 FE 11", 2, 36),  # armazém: apertar no título inteiro arrasta
    (0x946576, "83 FE 11", 2, 38),  # carrinho
    (0x945D56, "83 FE 11", 2, 38),  # pesquisa
    (0x945E76, "83 FE 11", 2, 38),  # filtro
]
# remendos de vários bytes: (endereço, assinatura, bytes novos)
PATCHES = [
    (0x86012B, "68 D6 00 00 00", "FF 76 1C 90 90"),  # armazém: ordem abre/fecha com o x atual da janela (push [esi+1Ch])
    (0x86019A, "68 D6 00 00 00", "FF 76 1C 90 90"),
]


def main():
    equip = '--equip' in sys.argv
    sys.argv = [a for a in sys.argv if a != '--equip']
    d = open(sys.argv[1], 'rb').read()
    exe = open(sys.argv[3] if len(sys.argv) > 3 else ORIG_EXE, 'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    n = struct.unpack_from('<H', d, pe + 6)[0]
    osz = struct.unpack_from('<H', d, pe + 20)[0]
    opt = pe + 24
    assert struct.unpack_from('<I', d, opt + 28)[0] == 0x10000000
    secs = {}
    for i in range(n):
        o = opt + osz + i * 40
        nm = d[o:o + 8].rstrip(b'\0').decode()
        vs, va, rs, rp = struct.unpack_from('<IIII', d, o + 8)
        secs[nm] = (va, vs, rs, rp)

    def r2o(rva):
        for va, vs, rs, rp in secs.values():
            if va <= rva < va + max(vs, rs):
                return rva - va + rp
        raise ValueError(hex(rva))

    tva, tvs, trs, trp = secs['.text']
    assert tva == 0x1000
    size = max(tvs, trs)
    blob = (bytearray(d[trp:trp + trs]) + bytearray(max(0, tvs - trs)))[:size]

    rd = struct.unpack_from('<II', d, opt + 96 + 5 * 8)
    relocs = []
    if rd[0]:
        o = r2o(rd[0]); end = o + rd[1]
        while o < end:
            page, bsz = struct.unpack_from('<II', d, o)
            for k in range((bsz - 8) // 2):
                e = struct.unpack_from('<H', d, o + 8 + k * 2)[0]
                t, off = e >> 12, e & 0xFFF
                if t == 3:
                    rva = page + off
                    assert tva <= rva < tva + size, hex(rva)
                    relocs.append(rva - tva)
                elif t != 0:
                    raise ValueError('reloc tipo %d' % t)
            o += bsz

    ed = struct.unpack_from('<II', d, opt + 96)
    eo = r2o(ed[0])
    nnames = struct.unpack_from('<I', d, eo + 24)[0]
    aof, aon, aoo = struct.unpack_from('<III', d, eo + 28)
    entries = {}
    for i in range(nnames):
        nm = d[r2o(struct.unpack_from('<I', d, r2o(aon) + i * 4)[0]):].split(b'\0')[0].decode()
        ordi = struct.unpack_from('<H', d, r2o(aoo) + i * 2)[0]
        entries[nm] = struct.unpack_from('<I', d, r2o(aof) + ordi * 4)[0] - tva

    def find(key):
        ks = [k for k in entries if key == k.strip('_@0123456789?') or key in k]
        exact = [k for k in ks if k.lstrip('_@').split('@')[0] == key]
        ks = exact or ks
        assert len(ks) == 1, (key, ks)
        return entries[ks[0]]

    sites = [(t[0], t[1], find(t[2]), t[3] if len(t) > 3 else 'jmp') for t in SITES]
    abss = []
    bytes_all = list(BYTES)
    if equip:
        sites += [(va, sig, find(sym), kind) for va, sig, sym, kind in SITES_EQUIP]
        bytes_all += BYTES_EQUIP
        abss = [(va, sig, find(sym)) for va, sig, sym in ABS_EQUIP]
    tramp_off = find('g_tramp')

    def orig(va, ln):
        o = va - 0x400000
        return ' '.join('%02X' % b for b in exe[o:o + ln])

    for va, sig, _, _k in sites:
        assert orig(va, len(sig.split())) == sig, (hex(va), orig(va, len(sig.split())), sig)
    for va, sig, sym in VTS:
        o = va - 0x400000
        have = ' '.join('%02X' % b for b in exe[o:o + 4])
        assert have == sig, (hex(va), have, sig)
    vts = [(va, sig, find(sym)) for va, sig, sym in VTS]
    for va, sig, new in PATCHES:
        assert orig(va, len(sig.split())) == sig, (hex(va), orig(va, len(sig.split())), sig)
    tramps = [(slot, va, ln, orig(va, ln)) for slot, va, ln in TRAMPS]

    hexs = ' '.join('%02X' % b for b in blob)
    lines = [hexs[i:i + 96] for i in range(0, len(hexs), 96)]
    blobjs = '\n\t\t+ "' + ' "\n\t\t+ "'.join(lines) + '"'
    sites_js = ',\n'.join('\t\t[0x%X, "%s", %d, "%s"]' % (va, sig, off, kind) for va, sig, off, kind in sites)
    vts_js = ',\n'.join('\t\t[0x%X, "%s", %d]' % v for v in vts)
    patches_js = ',\n'.join('\t\t[0x%X, "%s", "%s"]' % p for p in PATCHES)
    abs_js = ',\n'.join('\t\t[0x%X, "%s", %d]' % a for a in abss)
    tramps_js = ',\n'.join('\t\t[%d, 0x%X, %d, "%s"]' % t for t in tramps)
    bytes_js = ',\n'.join('\t\t[0x%X, "%s", %d, %d]' % b for b in bytes_all)

    q = '''///
/// \\brief Janelas do NexusRO gravadas direto no NexusRO.exe (sem DLL): Alt+S (habilidades) e Alt+E (inventario).
///        Codigo-fonte: NexusRO\\Aplicador de Executavel\\HexedAltS\\skillwnd.cpp (publicar.sh gera este arquivo).
///        As imagens (codex\\...) vem do GRF nexus_hexed.grf (DATA.INI).
///
NexusWindowsHexed = function(_)
{
	const BLOB = ""''' + blobjs + ''';
	const RELOCS = %s;
	const IMG_BASE = 0x%X;
	const TRAMP_OFF = %d;
	// [endereco, assinatura esperada, offset da funcao no bloco, tipo]: JMP/CALL para o bloco
	const SITES = [
%s
	];
	// [slot, endereco, tamanho, bytes originais]: trampolim = bytes originais + jmp de volta
	const TRAMPS = [
%s
	];
	// [endereco, assinatura, deslocamento, valor]
	const BYTES = [
%s
	];
	// [endereco da entrada da vtable, valor original, offset da funcao no bloco]
	const VTS = [
%s
	];
	// [endereco, assinatura, bytes novos]
	const PATCHES = [
%s
	];
	// [endereco, assinatura, offset do simbolo no bloco]: FF 35 <endereco absoluto do simbolo> (6 bytes)
	const ABS = [
%s
	];

	const hx = (b) => (b < 16 ? "0" : "") + b.toString(16).toUpperCase();
	const le32 = (v) => { v = v >>> 0; return [v & 0xFF, (v >>> 8) & 0xFF, (v >>> 16) & 0xFF, (v >>> 24) & 0xFF]; };

	$$(_, 1.1, `Conferir as rotinas nativas`)
	for (const [va, sig] of SITES.concat(BYTES.map(b => [b[0], b[1]])).concat(ABS.map(b => [b[0], b[1]])).concat(PATCHES.map(b => [b[0], b[1]])))
	{
		const phy = Exe.Vir2Phy(va, CODE);
		const have = (Exe.GetHex(phy, sig.split(' ').length) || "").replace(/ /g, "").toUpperCase();
		if (have !== sig.replace(/ /g, ""))
			throw Error("Rotina inesperada em 0x" + va.toString(16) + ": " + have);
	}

	for (const [va, sig] of VTS)
	{
		const have = (Exe.GetHex(Exe.Vir2Phy(va), 4) || "").replace(/ /g, "").toUpperCase();
		if (have !== sig.replace(/ /g, ""))
			throw Error("Entrada de vtable inesperada em 0x" + va.toString(16) + ": " + have);
	}

	$$(_, 2.1, `Reservar espaco para o bloco`)
	const bytes = BLOB.trim().split(/ +/).map(x => parseInt(x, 16));
	const [free, freeVir] = Exe.Allocate(bytes.length, 0x10);

	$$(_, 2.2, `Aplicar as relocacoes (delta = destino - base de compilacao)`)
	const delta = freeVir - IMG_BASE;
	for (const off of RELOCS)
	{
		const v = ((bytes[off] | (bytes[off + 1] << 8) | (bytes[off + 2] << 16) | (bytes[off + 3] << 24)) >>> 0) + delta;
		const w = le32(v);
		bytes[off] = w[0]; bytes[off + 1] = w[1]; bytes[off + 2] = w[2]; bytes[off + 3] = w[3];
	}
	Exe.SetHex(free, bytes.map(hx).join(" "));

	$$(_, 3.1, `Montar os trampolins (inicio original + jmp de volta)`)
	for (const [slot, va, len, orig] of TRAMPS)
	{
		const trVir = freeVir + TRAMP_OFF + slot * 16;
		const rel = (va + len) - (trVir + len + 5);
		Exe.SetHex(free + TRAMP_OFF + slot * 16, orig + " E9 " + le32(rel).map(hx).join(" "));
	}

	$$(_, 4.1, `Desviar as rotinas do cliente para o bloco`)
	for (const [va, sig, off, kind] of SITES)
	{
		const rel = (freeVir + off) - (va + 5);
		Exe.SetHex(Exe.Vir2Phy(va, CODE), (kind === "call" ? "E8 " : "E9 ") + le32(rel).map(hx).join(" ") + (kind === "jmp6" ? " 90" : ""));
	}
	for (const [va, sig, off] of ABS)
		Exe.SetHex(Exe.Vir2Phy(va, CODE), "FF 35 " + le32(freeVir + off).map(hx).join(" "));

	$$(_, 4.2, `Ajustes de bytes`)
	for (const [va, sig, disp, val] of BYTES)
		Exe.SetHex(Exe.Vir2Phy(va + disp, CODE), hx(val));
	for (const [va, sig, hex] of PATCHES)
		Exe.SetHex(Exe.Vir2Phy(va, CODE), hex);
	for (const [va, sig, off] of VTS)
		Exe.SetHex(Exe.Vir2Phy(va), le32(freeVir + off).map(hx).join(" "));

	return true;
};
''' % (str(relocs), BASE_TEXT, tramp_off, sites_js, tramps_js, bytes_js, vts_js, patches_js, abs_js)
    open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(q)
    print('bloco: %d bytes, %d relocacoes, %d desvios, g_tramp@%d' % (len(blob), len(relocs), len(sites), tramp_off))


if __name__ == '__main__':
    main()

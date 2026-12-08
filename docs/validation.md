# Validação do protótipo 0.2.0

Verificações realizadas em 8 de dezembro de 2026 no código `c083ac6`:

- [CI Windows aprovado](https://github.com/LuksMoreira/reaper-obs-audio-bridge/actions/runs/48181008623): configuração, compilação x64 Release, receptor, VST3, testes e ZIP de distribuição.
- Validator oficial VST3 do SDK fixado: 47 testes aprovados, zero falhas.
- CTest: núcleo SPSC; IPC em dois processos com continuidade de amostras, exclusividade, recuperação de processo morto, wrap de índice de 32 bits e fila cheia; playout com silêncio/fade e relógios virtuais em ±500 ppm por 60 segundos simulados em cada sentido.
- Teste do processador VST3 para IPC com áudio sintético, transparência da saída, silêncio, supressão de envio offline e consumidor ausente. Testa a implementação do processador, não um projeto real aberto no Reaper.
- Executável baixado do artefato CI iniciou nesta máquina: `--help` e `--list` funcionaram sem instalar runtime adicional ou abrir stream de reprodução. A enumeração mostrou somente saída Realtek ativa; não apareceu endpoint de reprodução de cabo virtual ativo.

Não realizados: abertura de stream no cabo, áudio real Reaper/OBS, chegada ao monitoramento, medição física de latência, CPU/RAM sob carga, estabilidade em hardware real, sleep/resume ou matriz de versões OBS. Não foi instalado driver, plugin no host, nem alterada configuração de áudio.

Próximo passo manual: disponibilizar um cabo virtual já escolhido/instalado e seu endpoint ativo, inserir a pasta VST3 no caminho reconhecido pelo Reaper e seguir README/usage.md. A ausência de cabo ativo impede validar a rota proposta nesta máquina sem uma instalação/ativação que o projeto não executou.

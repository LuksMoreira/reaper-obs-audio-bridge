# Arquitetura e limites

**Protótipo 0.2.0:** IPC, VST3 e WASAPI implementados com formato fixo 48 kHz, sem mudança dinâmica de formato. Itens descritos como próximos passos continuam pendentes; veja [estado atual](status.md).

## Emissor VST3

Windows x64, estéreo float32, 48 kHz como primeiro formato (validar também 44,1 kHz depois). Preservar áudio de entrada na saída; a captura da ponte não deve impedir o Reaper de processar quando o receptor desaparecer. Tratar buffers variáveis, canais silenciosos, ativação/desativação, bypass, precisão float64 por conversão limitada e render offline: não transmitir renders acelerados como áudio ao vivo.

No callback: somente cópia/conversão limitada e operações atômicas previamente validadas. Sem alocação, locks, espera, arquivo, log, COM, socket, criação de mapping ou reconexão. Pré-alocar e mapear fora do callback; não desmontar memória enquanto um callback a usa. Tocar páginas previamente reduz page faults, mas não elimina todas as causas de atraso do sistema.

## Transporte local implementado

Um produtor e um consumidor por stream. Mapping Windows `Local\...` com ACL restrita ao usuário e namespace da sessão; rejeita segundo consumidor/produtor vivo. Cabeçalho fixo: magic, versão, tamanho, taxa, PIDs, geração, índices alinhados, contadores, heartbeat e observações do host. Capacidade estéreo float32 fixa no protocolo v1. Não transmite ponteiros ou objetos STL. Mutex de setup com timeout existe somente fora do callback. PID morto pode ser recuperado ao anexar; PID reutilizado por outro processo vivo causa recusa conservadora, não takeover.

O núcleo `spsc_ring.hpp` é intraprocesso. O IPC em `ipc.hpp` usa inteiros Windows LONG/LONG64 alinhados e operações Interlocked, com barreira completa nas publicações/leituras. Produtor copia payload antes de publicar write; consumidor termina cópia antes de publicar read. Nunca confunde `std::atomic` com uma ABI IPC portável. Todos os acessos concorrentes a índices/contadores usam Interlocked. É contrato Windows x64, não protocolo multiplataforma.

Capacidade física limitada a 16384 frames estéreo = 128 KiB de payload, com alvo ajustável de 64 a 4096 frames, padrão 128. Capacidade máxima não é atraso desejado. 64 frames a 48 kHz representam 1,33 ms, 128 = 2,67 ms e 256 = 5,33 ms **apenas de ocupação alvo**, sem contar outras etapas. O controlador também considera os blocos do host e render: ocupação real oscila acima do alvo residual.

Fila cheia: descarta bloco novo inteiro e contabiliza frames descartados; o produtor nunca modifica o índice do consumidor nem sobrescreve slots em leitura. O consumidor descarta backlog próprio quando excede o limite, registra skip e aplica fade de entrada de 64 frames ao rebufferizar. Fila vazia: silêncio e contador missing. Fade de saída/crossfade de perdas ainda não implementado; cortes podem ser audíveis.

Receptor parado/ausente: produtor permanece limitado e nunca aguarda. Consumidor descarta backlog ao anexar e ao observar nova geração do emissor. Heartbeat é diagnóstico, não mecanismo de exclusão mútua. Reinício do emissor incrementa geração sem zerar índices; mudança de taxa/capacidade exige outro protocolo e não existe nesta versão. OBS fechado não para necessariamente o receptor: ele continua drenando para o cabo, sem saber se OBS está capturando. Falha de endpoint retorna erro e encerra o receptor; reconexão automática está pendente.

## Receptor e relógios

Um processo nativo com thread de áudio event-driven e thread de diagnóstico. Enumera endpoints WASAPI, exige ID explícito e não muda dispositivo padrão. Usa `IAudioClient3`, valida estéreo float32 48 kHz shared, consulta períodos e tenta o mínimo válido (ou `--period`). Mostra período/buffer reais. Falha de abertura não tenta fallback; usuário pode selecionar outro período válido explicitamente. Exclusive não implementado. Menor período aumenta wakeups/CPU: medir nesta máquina.

O receptor escreve no lado de reprodução do cabo; o OBS captura o lado de gravação correspondente. Nunca escrever diretamente num endpoint de captura. Sem cabo/driver próprio a rota proposta está incompleta. Captura por aplicativo/loopback não cria endpoint independente e pode depender da rota de reprodução; deve ser apenas experimento separado, sem promessa de substituir o cabo.

Relógios de áudio Reaper/endpoint podem divergir mesmo a 48 kHz. O receptor usa servo PI de ocupação filtrada, limitado a ±1000 ppm e slew de 5 ppm por chamada, com interpolação linear. Registra frames, posição/frequência/QPC do IAudioClock e correção aplicada; correção não equivale a medição direta do drift. Testes de relógios virtuais exercitam ±500 ppm, mas dispositivos reais e qualidade musical ainda precisam de validação prolongada. Não depende somente de drops para corrigir pequenas diferenças de clock.

## Orçamento e medição

Latência ouvida = entrada/instrumento + bloco e plugins/PDC do Reaper + fila IPC + render WASAPI + cabo virtual + captura/buffering OBS + monitoramento OBS + saída Windows/driver/DAC. A soma depende de filas e alinhamentos; não somar somente tamanhos configurados como se fossem medições. Nenhuma etapa impõe aqui um teto verificado para o total. Não prometer sub-10 ms ou outro valor sem medir o caminho completo.

Medir ocupação mínima/média/p95/p99/máxima, underruns e frames de silêncio, overflows e drops, resyncs, drift, período real, falhas de endpoint, tempo de callback, CPU e working set. Agregar fora do callback e exportar CSV sob demanda, sem log por bloco. Separar atraso de transporte do atraso até os fones.

Para medir sem escuta direta do Reaper: gerar impulso com timestamp e gravar a referência e o sinal capturado pelo OBS para correlação (mede chegada ao OBS). Para incluir a saída de monitoramento, capturar eletricamente a saída dos fones por interface/loopback físico com referência simultânea e calibrar o atraso do dispositivo de medição. Captura do loopback WASAPI aproxima o ponto digital, não comprova latência acústica/DAC. Se esse acesso não existir, informar que a latência final continua não medida.

Testar 30–60 minutos e depois carga simultânea real, queda/reabertura do receptor e OBS, sleep/resume, mudança de endpoint, formatos e tamanho de bloco. Menor buffer estável é escolhido pelos resultados e pela avaliação do usuário, sem subir silenciosamente para centenas de ms. Overload pode causar cortes em qualquer solução.

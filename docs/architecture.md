# Arquitetura e limites

**Nota 0.2.0:** este é o desenho inicial. Consulte [estado atual](status.md): IPC, VST3 e WASAPI já implementados com formato fixo 48 kHz, sem handshake de mudança de formato; reconexão do endpoint e parte das métricas permanecem planejadas. Capacidade física do protótipo: 16384 frames, 128 KiB de payload, sem impor essa ocupação como atraso.

## Emissor VST3

Windows x64, estéreo float32, 48 kHz como primeiro formato (validar também 44,1 kHz depois). Preservar áudio de entrada na saída; a captura da ponte não deve impedir o Reaper de processar quando o receptor desaparecer. Tratar buffers variáveis, canais silenciosos, ativação/desativação, bypass, precisão float64 por conversão limitada e render offline: não transmitir renders acelerados como áudio ao vivo.

No callback: somente cópia/conversão limitada e operações atômicas previamente validadas. Sem alocação, locks, espera, arquivo, log, COM, socket, criação de mapping ou reconexão. Pré-alocar e mapear fora do callback; não desmontar memória enquanto um callback a usa. Tocar páginas previamente reduz page faults, mas não elimina todas as causas de atraso do sistema.

## Transporte local a implementar

Um produtor e um consumidor por stream. Mapping Windows `Local\...` com ACL restrita ao usuário, identificador de instância e sessão; rejeitar segundo consumidor/produtor. Cabeçalho de layout fixo: magic, versão major/minor, tamanho, formato, capacidade em frames, geração, índices alinhados, contadores e heartbeat. Validar tamanhos, overflow aritmético e formato antes de acessar payload. Não transmitir ponteiros ou objetos STL.

O núcleo C++ existente é intraprocesso. Para IPC usar layout de inteiros com alinhamento explícito e operações Interlocked adequadas no Windows x64, com contrato de ordenação publicado; não supor que `std::atomic` seja uma ABI IPC portável. Documentar offsets e testar dois processos antes de ligar ao áudio.

Capacidade física limitada (por exemplo 2048 frames estéreo = 16 KiB de payload), com ocupação alvo ajustável inicialmente 64/128/256 frames. Capacidade máxima não é atraso desejado. 64 frames a 48 kHz representam 1,33 ms, 128 = 2,67 ms e 256 = 5,33 ms **apenas de ocupação da fila**, sem contar outras etapas.

Fila cheia: descartar bloco novo inteiro e contabilizar frames descartados; o produtor nunca modifica o índice pertencente ao consumidor. O consumidor pode descartar backlog próprio para alcançar dados recentes, registrando descontinuidade e aplicando fade curto. Não sobrescrever slots ainda em leitura. Fila vazia: completar com silêncio e contar frames ausentes. Políticas de fade e recuperação ainda não estão no scaffold.

Receptor parado/ausente: produtor permanece limitado e nunca aguarda. No retorno, consumidor descarta backlog anterior antes de iniciar; não reproduzir áudio antigo. Heartbeat é diagnóstico, não mecanismo de exclusão mútua. Reinícios, mudanças de sample rate e redimensionamento usam nova geração e handshake fora do callback; não zerar índices compartilhados durante atividade. OBS fechado não necessariamente para o receptor: detectar também estado do endpoint e evitar acumulação.

## Receptor e relógios

Um processo nativo pequeno com thread de áudio event-driven. Enumerar explicitamente endpoints WASAPI e salvar ID; não mudar dispositivo padrão. Consultar `IAudioClient3` para formato e períodos suportados e tentar o menor período válido. Oferecer fallback explícito, com período real exibido. Shared mode facilita coexistência; exclusive pode falhar se outro cliente ocupar o endpoint e não é padrão presumido. Menor período aumenta wakeups/CPU: medir nesta máquina.

O receptor escreve no lado de reprodução do cabo; o OBS captura o lado de gravação correspondente. Nunca escrever diretamente num endpoint de captura. Sem cabo/driver próprio a rota proposta está incompleta. Captura por aplicativo/loopback não cria endpoint independente e pode depender da rota de reprodução; deve ser apenas experimento separado, sem promessa de substituir o cabo.

Relógio de áudio do Reaper e clock de render do endpoint podem divergir. Registrar ocupação e sua inclinação, frames produzidos/consumidos, QPC, frequência e posição de `IAudioClock`; estimar drift em ppm. Implementar resampling adaptativo no receptor, com limites e slew suaves, antes de exigir estabilidade prolongada. Mesmo 48 kHz em ambos não garante clocks idênticos. Evitar corrigir drift somente com drops periódicos audíveis.

## Orçamento e medição

Latência ouvida = entrada/instrumento + bloco e plugins/PDC do Reaper + fila IPC + render WASAPI + cabo virtual + captura/buffering OBS + monitoramento OBS + saída Windows/driver/DAC. A soma depende de filas e alinhamentos; não somar somente tamanhos configurados como se fossem medições. Nenhuma etapa impõe aqui um teto verificado para o total. Não prometer sub-10 ms ou outro valor sem medir o caminho completo.

Medir ocupação mínima/média/p95/p99/máxima, underruns e frames de silêncio, overflows e drops, resyncs, drift, período real, falhas de endpoint, tempo de callback, CPU e working set. Agregar fora do callback e exportar CSV sob demanda, sem log por bloco. Separar atraso de transporte do atraso até os fones.

Para medir sem escuta direta do Reaper: gerar impulso com timestamp e gravar a referência e o sinal capturado pelo OBS para correlação (mede chegada ao OBS). Para incluir a saída de monitoramento, capturar eletricamente a saída dos fones por interface/loopback físico com referência simultânea e calibrar o atraso do dispositivo de medição. Captura do loopback WASAPI aproxima o ponto digital, não comprova latência acústica/DAC. Se esse acesso não existir, informar que a latência final continua não medida.

Testar 30–60 minutos e depois carga simultânea real, queda/reabertura do receptor e OBS, sleep/resume, mudança de endpoint, formatos e tamanho de bloco. Menor buffer estável é escolhido pelos resultados e pela avaliação do usuário, sem subir silenciosamente para centenas de ms. Overload pode causar cortes em qualquer solução.

# Fontes oficiais e decisões

Consultadas em 8 de dezembro de 2026. As páginas podem evoluir; fixar versões/commits ao integrar dependências.

- [OBS — Audio Sources](https://obsproject.com/kb/audio-sources): entradas de áudio padrão e risco de duplicação com captura global. Fundamenta usar fonte de entrada de áudio e verificar duplicação/eco.
- [Steinberg — Processing](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Processing.html): particularidades de processamento VST3; implementar lifecycle completo, sem supor que process e ativação ocorram sempre juntos.
- [SDK VST3 oficial](https://github.com/steinbergmedia/vst3sdk): código, exemplos, ferramentas e licença do SDK. O repositório consultado apresenta MIT; páginas antigas do portal ainda descrevem licenciamento anterior. Conferir LICENSE da revisão fixada, sem depender de FAQ antiga. SDK ainda não incorporado.
- [Microsoft — Low Latency Audio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio): caminhos de baixa latência e limites impostos por drivers/engine. Fundamenta medir e consultar capacidades, sem prometer um período universal.
- [IAudioClient3::GetSharedModeEnginePeriod](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-getsharedmodeengineperiod): mínimo, máximo e múltiplos válidos por formato. Pedir 64 frames arbitrariamente pode ser inválido.
- [InitializeSharedAudioStream](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-initializesharedaudiostream): contrato do stream shared e flag event-driven; erros são reportados sem fallback oculto pelo receptor.
- [IAudioClock::GetPosition](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition): posição depende da frequência do clock e QPC é normalizado em 100 ns. Esses campos estão no CSV e não representam latência total.
- [MMCSS](https://learn.microsoft.com/en-us/windows/win32/procthread/multimedia-class-scheduler-service): priorização de threads multimídia. O receptor solicita Pro Audio, sem mudar registro/timer global nem garantir prazo sob sobrecarga.
- [Microsoft — SysVAD](https://github.com/microsoft/Windows-driver-samples/blob/main/audio/sysvad/README.md): exemplo WDM de dispositivo virtual; ponto de estudo para driver, não cabo pronto para distribuir.
- [Microsoft — Kernel-mode code signing and integrity](https://learn.microsoft.com/en-us/windows/security/operating-system-security/driver-security/kernel-mode-code-signing-and-integrity): exigências de confiança e assinatura de drivers. Um driver próprio envolve distribuição/assinatura além da programação do receptor.

As recomendações de projeto (fila limitada, alvo de ocupação e fases) são decisões deste projeto, não garantias fornecidas por essas fontes.

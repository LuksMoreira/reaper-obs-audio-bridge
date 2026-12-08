# Dependências

Código próprio: licença MIT, veja LICENSE.

O build do emissor baixa o VST 3 SDK oficial da Steinberg, fixado no commit
`3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96`, incluindo os submódulos base,
cmake, pluginterfaces e public.sdk fixados por esse commit. Essa revisão usa
MIT; sua licença é incluída no pacote como VST3-SDK-LICENSE.txt. Os arquivos
dos submódulos conservam seus avisos de copyright. VST é marca da Steinberg
Media Technologies GmbH. Não há afiliação ou certificação pela Steinberg.

Windows SDK, WASAPI e MMCSS são interfaces do Windows; não são redistribuídos
como drivers pelo projeto. Build Windows usa runtime MSVC estático conforme
configuração explícita do projeto e do SDK VST3; confirmar a dependência no binário gerado antes de
distribuição fora do protótipo.

Nenhum cabo/driver virtual de terceiros está incluído. A licença, instalação,
periodicidade e suporte desse dispositivo são independentes deste projeto.

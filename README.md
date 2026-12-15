# Memphis Sampler (VST3)

Sampler de 16 pads inspirado no workflow de drum machines 12-bit dos anos 90.
Sem samples embutidos: voce carrega os seus (wav/aif/flac/ogg).

- Pads em C1 (nota 36) ate D#2 (nota 51)
- Por pad: Tune, Decay, Level, Pan, Reverse, Gate, Choke group (0-4, p/ hi-hat aberto/fechado)
- Global: Bits (4-16), Sample Rate (3k-48k), Drive, Lowpass, Master
- Arraste varios arquivos de uma vez em cima de um pad: eles vao preenchendo os pads em sequencia
- Os caminhos dos samples ficam salvos no projeto da DAW

## Compilar no GitHub
1. Crie um repositorio e suba esta pasta
2. Aba **Actions** -> o build roda sozinho (ou "Run workflow")
3. Baixe o artifact (Windows ou macOS)
4. Copie o `Memphis Sampler.vst3` pra `C:\Program Files\Common Files\VST3` (Windows) ou `~/Library/Audio/Plug-Ins/VST3` (macOS)

## Receita Memphis
Bits 12, Rate ~22000 Hz, Drive 0.2-0.4, Lowpass ~9000 Hz. Tune de -5 a -12 st em vocal/hat, Decay curto no kick.

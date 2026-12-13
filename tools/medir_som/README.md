# Normalizador de volume: medição fora do app (estudo da 1.5)

Os candidatos a normalizador (os filtros do FFmpeg que a libmpv do Cue já tem: `dynaudnorm`,
`speechnorm`, `acompressor` + `alimiter`, `loudnorm`, o canal central na frente) medidos antes de
qualquer mudança no Cue. Nada disto entra no app.

## Aqui (Linux): um filme sintético, os filtros sozinhos

    python3 tools/medir_som/filme_sintetico.py filme.wav   # precisa de espeak-ng, numpy, scipy
    python3 -I tools/medir_som/medir.py filme.wav marcas.json resultado.json   # e PyAV (pip install av)

O filme tem fala no canal central, música nos lados, explosões, sussurro e um piloto de 19 kHz
constante: o quanto o piloto sai alterado é o ganho que o filtro aplicou em cada instante (o buraco
depois da explosão, a respiração no silêncio, o começo depois de um pulo). Mede também quanto som o
filtro segura antes de soltar (a espera) e o processador, filtro por filtro.

## No PC: os filmes de verdade, pelo motor do Cue

    make sound-level CXX=x86_64-w64-mingw32-g++-posix CC=x86_64-w64-mingw32-gcc-posix   # build/cue-som.exe

`cue-som.exe RESULTADO.txt PASTA-DOS-TRECHOS FILME [FILME...]`, com a `libmpv-2.dll` do Cue ao lado
(o `medir-som.bat` do TESTAR faz isso). Para cada filme: ouve o som inteiro como a sincronia ouve
(onde tem fala, pela libfvad), acha os três piores estrondos com fala logo depois e um minuto calmo,
passa cada candidato por eles, mede seis pulos pelo filme (quanto o som demora a voltar) e grava 24 s
do pior momento em WAV, um por candidato, para ouvir no Cue.

O mesmo código roda no Linux contra a libmpv do sistema (só para conferir as contas):

    gcc -O2 -Ithird_party/libfvad/include -c ... (os .c da libfvad)
    g++ -std=c++20 -O2 -Ithird_party/libfvad/include tools/medir_som/medir_som.cpp fvad/*.o -ldl

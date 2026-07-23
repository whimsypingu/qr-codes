@echo off
echo Compiling STB...
gcc -Os -c stb_impl.c -o stb_impl.o

echo Linking binary...
gcc -Os -s main.c canvas.c encode.c target.c stb_impl.o -o qr

echo Done!

if exist qr.exe (
    for %%I in (qr.exe) do echo Final binary size: %%~zI bytes
) else (
    echo Error: qr.exe was not created.
)
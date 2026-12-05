# Author.png next to this Makefile is built into the exe (About > developer picture)
AUTHOR_DEF = $(if $(wildcard Author.png),-DHAVE_AUTHOR,)
CFLAGS = -O2 -s -std=gnu11 -w -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=implicit-function-declaration
LIBS = -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -lmsimg32 -lwinmm -static
SETUP_LIBS = -lgdi32 -luser32 -lshell32 -lcomdlg32 -lcomctl32 -lole32 -luuid -lshlwapi -ladvapi32 -static

# make          -> the two programs
# make setup    -> also the two Setup installers (each one contains both programs)
all: WinShellFM_x86.exe WinShellFM_x64.exe

app_x86.o: app.rc app.ico
	i686-w64-mingw32-windres $(AUTHOR_DEF) app.rc -O coff -o $@
app_x64.o: app.rc app.ico
	x86_64-w64-mingw32-windres $(AUTHOR_DEF) app.rc -O coff -o $@

WinShellFM_x86.exe: winshell_fm.c app_x86.o
	i686-w64-mingw32-gcc $(CFLAGS) -municode -mwindows winshell_fm.c app_x86.o -o $@ $(LIBS)

WinShellFM_x64.exe: winshell_fm.c app_x64.o
	x86_64-w64-mingw32-gcc $(CFLAGS) -municode -mwindows winshell_fm.c app_x64.o -o $@ $(LIBS)

payload_x86.exe: WinShellFM_x86.exe
	cp $< $@
payload_x64.exe: WinShellFM_x64.exe
	cp $< $@

setup_x86.o: setup.rc app.ico payload_x86.exe payload_x64.exe
	i686-w64-mingw32-windres setup.rc -O coff -o $@
setup_x64.o: setup.rc app.ico payload_x86.exe payload_x64.exe
	x86_64-w64-mingw32-windres setup.rc -O coff -o $@

WinShellFM_Setup_x86.exe: setup.c setup_x86.o
	i686-w64-mingw32-gcc $(CFLAGS) -municode -mwindows setup.c setup_x86.o -o $@ $(SETUP_LIBS)

WinShellFM_Setup_x64.exe: setup.c setup_x64.o
	x86_64-w64-mingw32-gcc $(CFLAGS) -municode -mwindows setup.c setup_x64.o -o $@ $(SETUP_LIBS)

setup: all WinShellFM_Setup_x86.exe WinShellFM_Setup_x64.exe

clean:
	rm -f WinShellFM_*.exe payload_*.exe app_*.o setup_*.o

.PHONY: all setup clean

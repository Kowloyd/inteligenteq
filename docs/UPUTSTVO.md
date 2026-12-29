# Resonance Hunter: uputstvo

## Kako do gotovog plugina

**Bez instaliranja alata (GitHub).** Na kartici Actions otvorite posljednji uspješan „Windows build“; na dnu stranice, pod Artifacts, nalazi se plugin. Build se pokreće pri svakoj izmjeni. Za macOS i Linux ručno pokrenite „macOS and Linux build“ (Run workflow).

**Na Macu.** Instalirajte Xcode i CMake, pa u Terminalu iz foldera projekta:

    ./scripts/build-macos.sh
    ./scripts/install-macos.sh

Druga skripta kopira AU i VST3 u vaše foldere i pokreće Appleovu provjeru `auval`. Zatim ponovo pokrenite Logic.

**Na Windowsu.** Visual Studio 2022 (C++) i CMake, zatim `powershell -File scripts/build-windows.ps1`. Rezultat `Resonance Hunter.vst3` kopirajte u `C:\Program Files\Common Files\VST3`.

Plugin preuzet sa interneta nije potpisan, pa ga macOS blokira. Za sopstveni računar:

    xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/"Resonance Hunter.component"

## Prvi koraci

1. Stavite plugin na traku i izaberite preset iz grupe INSTRUMENTS ili MIXING.
2. Uključite **LISTEN > REMOVED**: čujete samo ono što plugin uklanja. Ako čujete melodiju, povećajte TRANSPARENCY ili smanjite SENSITIVITY.
3. Vratite na PROCESSED i uporedite sa BYPASS.

## Režimi

- **AUTOMATIC**: sam pronalazi i utišava rezonance. Vaše filtere ne dira.
- **MANUAL**: rade samo filteri koje ste sami napravili.
- **HYBRID**: predlaže, a obrađuje tek ono što prihvatite sa ACCEPT. LOCK štiti filter od svake izmjene.

## Rad u spektru

| Radnja | Rezultat |
|---|---|
| Dvoklik na prazno / na filter | novi filter / brisanje |
| Prevlačenje | frekvencija i dubina (Shift: samo frekvencija, Alt: samo dubina) |
| Točkić | Q |
| Desni klik | režim, bypass, lock, brisanje |

## Učenje

Na stranici RESONANCE MEMORY izaberite trajanje, pritisnite START LEARNING i pustite materijal, najbolje sa što više različitih tonova. Zatim APPROVE za ono što treba utišavati ili IGNORE za ono što je dio zvuka instrumenta. Profil možete sačuvati i učitati u drugom projektu.

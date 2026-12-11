# RB0083 — Display LCD 3,5" Touchscreen para Raspberry Pi (MPI3501)

Driver do **Display LCD 3.5" Touchscreen (RB0083)**, controlador ILI9486/ILI9488,
toque resistivo XPT2046/ADS7846, 480 × 320 via SPI/GPIO — para Raspberry Pi OS
atual (Bookworm/Trixie), onde o instalador GoodTFT original (`LCD-show`)
frequentemente resulta em tela branca ou desktop que não inicia.

Esta pasta traz uma **versão preparada e testada pela RoboBuilders**, baseada no
projeto upstream [katzenjens/lcd32](https://github.com/katzenjens/lcd32)
(licença GPL-3.0 — ver `lcd32/LICENSE`), que usa o Xorg **fbdev direto no LCD**
(`/dev/fb1`), sem precisar do programa de cópia `fbcp`.

## Instalação rápida

Pré-requisitos:

- Raspberry Pi OS atualizado (`sudo apt update && sudo apt upgrade -y`);
- Backend gráfico **X11** selecionado no `raspi-config` (o Wayland não funciona
  com este driver);
- Na primeira inicialização de placas **sem Wi-Fi integrado** (Pi B+/2B, Zero),
  conecte um **cabo Ethernet** ao roteador.

```bash
git clone https://github.com/luanvieiramendes/ROBOBUILDERS.git
cd ROBOBUILDERS/RB0083
sudo ./install-rb0083.sh
sudo reboot
```

Também é possível usar o instalador upstream como baixado, em `lcd32/install35.sh`
(`./install35.sh` dentro da pasta `lcd32/`). O nosso `install-rb0083.sh` apenas
automatiza os mesmos passos com os ajustes testados descritos abaixo.

## O que o instalador faz

1. Faz backup de `config.txt`, `cmdline.txt`, `rc.local`, `console-setup` e
   `lightdm.conf` em `~/backup-rb0083-<data-hora>/`;
2. Instala `xserver-xorg-input-evdev` e `xinput-calibrator`;
3. Copia o overlay `waveshare35a.dtbo` para `/boot/firmware/overlays/` e as
   configurações do Xorg (`99-fbdev` em `/dev/fb1`, `45-evdev`, calibração do
   toque e `20-noglamor`) para `/usr/share/X11/xorg.conf.d/`;
4. Aplica o `config35.txt` com `dtoverlay=waveshare35a:rotate=90`;
5. Acrescenta `fbcon=map:10 fbcon=font:ProFont6x11` ao `cmdline.txt`
   **mantendo o arquivo em uma única linha** (o kernel ignora linhas seguintes);
6. Instala o `rc.local` com `con2fbmap 1 1` (console no LCD) e o `console-setup`;
7. Configura o autostart para placas mais antigas: boot em console com
   autologin no tty1 + `startx` pelo `.profile` (snippet `add_startx.txt` do
   upstream). Se preferir o LightDM, ele também é corrigido neste instalador
   (sessão `LXDE` em vez de `LXDE-pi-x` no `lightdm.conf`), bastando voltar o
   padrão para `graphical.target`.

## Rotação

Em `/boot/firmware/config.txt`, valores **absolutos** do overlay
`waveshare35a`:

| Valor | Orientação |
|---|---|
| `rotate=0` | Retrato |
| `rotate=90` | Paisagem (padrão) |
| `rotate=180` | Retrato invertido |
| `rotate=270` | Paisagem invertida |

Para o toque em `libinput`, ajuste com `Option "TransformationMatrix"` em
`/usr/share/X11/xorg.conf.d/40-libinput.conf`, conforme o README upstream
(`lcd32/UPSTREAM-README.md`). Com o driver `evdev` (padrão deste instalador),
a calibração vem de `99-calibration.conf`.

## Teste realizado

- **Placa:** Raspberry Pi **Model B+ Rev 1.2** (ARMv6 single-core — boot,
  expansão do rootfs e instalações são lentos, o que é normal nesse modelo)
- **Sistema:** Raspberry Pi OS **Legacy (Bookworm) 32-bit**, acesso SSH por
  Ethernet no primeiro boot (`pi@raspberrypi.local`)
- **Resultado:** console e desktop LXDE (X11) renderizados diretamente no LCD
  em 480 × 320 paisagem, com toque ADS7846 via `evdev`

O upstream declara suporte do Pi 1 ao Pi 5 (incluindo Zero/Zero 2 W) com
Debian 13 Trixie; em Pi antigo, siga a recomendação de boot em linha de
comando + `startx` do README dele.

## Restaurar

O upstream traz `restore.sh` no repositório original; nesta pasta, restaure os
arquivos da sua pasta `~/backup-rb0083-<data-hora>/` para os destinos de
origem e reinicie.

## Solução de problemas

- **Tela branca (só backlight):** confira se `/dev/fb1` existe
  (`ls /dev/fb*`, `dmesg | grep -i ili9486`) e o encaixe nos pinos 1–26 do GPIO.
  No método GoodTFT antigo, o sintoma costuma ser a corrida do `fbcp` no
  `rc.local` ("Unable to open secondary display") ou o Xorg sem telas
  (`no screens found`, driver `fbturbo` ausente no Bookworm) — o método desta
  pasta evita os dois.
- **Imager falha ao gravar o cartão no Windows 11:** permita o
  `rpi-imager.exe` no Acesso Controlado a Pastas do Defender
  (Segurança do Windows → Proteção contra ransomware → Permitir um aplicativo).

## Créditos e licença

Baseado em [katzenjens/lcd32](https://github.com/katzenjens/lcd32), commit
`2312bd007911122ef3651267cef3d04ea1716e05`, de **katzenjens**, licenciado sob
**GPL-3.0** (arquivos em `lcd32/`, incluindo `lcd32/LICENSE` e
`lcd32/UPSTREAM-README.md`). Adaptações da RoboBuilders: instalador
`install-rb0083.sh` (backup nomeado, `cmdline.txt` em linha única, autostart
tty1+`startx`, correção da sessão do LightDM) e este README em português.

Manual completo do produto no blog RoboBuilders:
**Display LCD 3.5 Touch no Raspberry Pi: Instalação, Drivers e Configuração**.

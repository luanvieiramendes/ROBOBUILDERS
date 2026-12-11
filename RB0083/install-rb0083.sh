#!/bin/bash
# RoboBuilders RB0083 - instalador do display LCD 3.5" Touchscreen (MPI3501)
# Baseado em katzenjens/lcd32 (GPL-3.0), commit 2312bd007911122ef3651267cef3d04ea1716e05.
# Adaptacoes RoboBuilders: backup nomeado, cmdline em linha unica, autostart
# em console (tty1) + startx para placas antigas e correcao da sessao do LightDM.
# Uso: sudo ./install-rb0083.sh   (depois: sudo reboot)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="$SCRIPT_DIR/lcd32"
AUTOLOGIN_USER="${RB0083_USER:-${SUDO_USER:-pi}}"

if [ "$(id -u)" -ne 0 ]; then
  echo "ERRO: execute com sudo: sudo ./install-rb0083.sh" >&2
  exit 1
fi

for f in waveshare35a.dtbo 99-fbdev.conf 45-evdev.conf 99-calibration.conf 20-noglamor.conf config35.txt rc.local console-setup add_startx.txt; do
  if [ ! -f "$SRC/$f" ]; then
    echo "ERRO: arquivo nao encontrado em lcd32/: $f" >&2
    exit 1
  fi
done

BACKUP_DIR="$HOME/backup-rb0083-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$BACKUP_DIR"
for f in /boot/firmware/config.txt /boot/firmware/cmdline.txt /etc/rc.local /etc/default/console-setup /etc/lightdm/lightdm.conf; do
  [ -f "$f" ] && cp -f "$f" "$BACKUP_DIR/" 2>/dev/null || true
done
echo "Backup dos arquivos atuais em: $BACKUP_DIR"

# Pacotes de toque (evdev + calibrador), como no instalador upstream.
DEBIAN_FRONTEND=noninteractive apt-get install -y xserver-xorg-input-evdev xinput-calibrator

# Overlay do display (ILI9486) e configuracoes do Xorg (fbdev direto em /dev/fb1).
mkdir -p /boot/firmware/overlays
cp -f "$SRC/waveshare35a.dtbo" /boot/firmware/overlays/waveshare35a.dtbo
cp -f "$SRC/99-fbdev.conf" "$SRC/45-evdev.conf" "$SRC/99-calibration.conf" "$SRC/20-noglamor.conf" /usr/share/X11/xorg.conf.d/
chmod 444 /usr/share/X11/xorg.conf.d/20-noglamor.conf
# Remove um xorg.conf completo que forcaria modesetting, se houver (conflita com fbdev).
[ -f /etc/X11/xorg.conf ] && mv /etc/X11/xorg.conf "$BACKUP_DIR/xorg.conf.removido" || true

# Configuracao de boot do display: waveshare35a:rotate=90 (paisagem, valores absolutos)
cp -f "$SRC/config35.txt" /boot/firmware/config.txt

# cmdline: mantem UMA linha e adiciona o mapeamento do console para o LCD (fb1).
python3 - <<'PY'
p = "/boot/firmware/cmdline.txt"
tokens = open(p).read().split()
tokens = [t for t in tokens if not t.startswith("fbcon=")]
tokens += ["fbcon=map:10", "fbcon=font:ProFont6x11"]
open(p, "w").write(" ".join(tokens) + "\n")
PY

cp -f "$SRC/rc.local" /etc/rc.local
chmod 655 /etc/rc.local
cp -f "$SRC/console-setup" /etc/default/console-setup

# Sessao do LightDM: o nome LXDE-pi-x (Wayland) nao existe em X11; troca para LXDE.
if [ -f /etc/lightdm/lightdm.conf ]; then
  sed -i 's/LXDE-pi-x/LXDE/g' /etc/lightdm/lightdm.conf || true
fi

# Autostart para placas mais antigas (recomendacao do upstream):
# boot em console com autologin no tty1 + startx pelo .profile.
systemctl set-default multi-user.target
mkdir -p /etc/systemd/system/getty.target.wants /etc/systemd/system/getty@tty1.service.d
ln -sf /lib/systemd/system/getty@.service /etc/systemd/system/getty.target.wants/getty@tty1.service
printf '[Service]\nExecStart=\nExecStart=-/sbin/agetty --autologin %s --noclear %%I $TERM\n' "$AUTOLOGIN_USER" > /etc/systemd/system/getty@tty1.service.d/autologin.conf

USER_HOME="$(getent passwd "$AUTOLOGIN_USER" | cut -d: -f6)"
if [ -n "$USER_HOME" ] && [ -f "$SRC/add_startx.txt" ]; then
  grep -q 'desktop autostart' "$USER_HOME/.profile" 2>/dev/null || cat "$SRC/add_startx.txt" >> "$USER_HOME/.profile"
fi

sync
echo "Instalacao RB0083 concluida. Reinicie com: sudo reboot"

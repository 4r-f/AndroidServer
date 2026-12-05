# AndroidServer (Türkçe)

Samsung Galaxy Grand Prime+ (SM-G532F) cihazını Android'siz, minimal bir Linux sunucuya çeviren proje.

## Neler var?

- armhf Alpine Linux, rootfs **eMMC `p29`** üzerinde
- Dokunmatik Qt5 panel: Durum, Servisler, Ağ, Disk, Güç, Terminal
- **Gerçek terminal** (QTermWidget): canlı çıktı, `apk`, `top`, `nano`, ekran klavyesi
- **Filebrowser** web arayüzü: `http://CIHAZ_IP:8080`
- **Pil koruması**: %80'de şarjı kes, %75'te aç, 45 °C sıcaklık koruması
- SSH, WiFi, servis yönetimi, otomatik açılış
- İngilizce varsayılan arayüz; cihazda Türkçe için `/etc/panel.conf` içinde `PANEL_LANG=tr`

## Kurulum

Ayrıntılı adımlar İngilizce dokümanlarda:

- [README.md](README.md)
- [docs/INSTALL.md](docs/INSTALL.md)
- [docs/RECOVERY.md](docs/RECOVERY.md)
- [docs/BATTERY.md](docs/BATTERY.md)
- [docs/WEBUI.md](docs/WEBUI.md)
- [docs/HARDWARE.md](docs/HARDWARE.md)

## Önemli

- Repoda **WiFi şifresi, root parolası, SSH anahtarı, EFS/IMEI veya vendor firmware yoktur**.
- Kendi cihazınızdan yedek alın; boot/recovery yazmadan önce [docs/RECOVERY.md](docs/RECOVERY.md) okuyun.
- Web arayüzünün varsayılan şifresini ilk girişte değiştirin.
- Cihazı internete doğrudan açmayın; WireGuard gibi bir VPN kullanın.

## Lisans

Kendi kodumuz MIT; Qt5, QTermWidget, Filebrowser ve DejaVu fontları kendi lisanslarına tabidir. Ayrıntı: [docs/THIRD_PARTY.md](docs/THIRD_PARTY.md).

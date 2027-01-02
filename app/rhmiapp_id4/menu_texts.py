#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# The menu's texts in the driver's language. iDrive itself takes the right language: the menu app only says a text's number
# (bmw::TextID, as BMW's own SecurityMenu does), and make_db.py writes one file of texts per language.
#   python menu_texts.py          writes menu_texts.h again (number and English text) after a change here
# {app} is this entry's name, {other} the other one's. A new text goes to the end of its list: the numbers follow the order.
# Not checked by native speakers: corrections are welcome.
import os
HERE = os.path.dirname(os.path.abspath(__file__))
LANGS = ("en", "de", "es", "fr", "it", "pt", "ru", "pl", "hu", "tr")
T = lambda *t: t if len(t) == len(LANGS) else (_ for _ in ()).throw(ValueError(t))

# the page's own rows: number -> texts (NbtAad4.xml's textIdModels)
FIXED = {
    2: T("Open {app}", "{app} öffnen", "Abrir {app}", "Ouvrir {app}", "Apri {app}", "Abrir {app}", "Открыть {app}", "Otwórz {app}", "{app} megnyitása", "{app} aç"),
    3: T("Restart {app}", "{app} neu starten", "Reiniciar {app}", "Redémarrer {app}", "Riavvia {app}", "Reiniciar {app}", "Перезапустить {app}", "Uruchom ponownie {app}", "{app} újraindítása", "{app} yeniden başlat"),
    4: T("Stop {app}", "{app} beenden", "Detener {app}", "Arrêter {app}", "Ferma {app}", "Parar {app}", "Остановить {app}", "Zatrzymaj {app}", "{app} leállítása", "{app} durdur"),
    5: T("Start with the car", "Mit dem Auto starten", "Iniciar con el coche", "Démarrer avec la voiture", "Avvia con l'auto", "Iniciar com o carro", "Запускать с машиной", "Uruchamiaj z autem", "Indítás az autóval", "Araçla birlikte başlat"),
    6: T("Reboot head unit", "Headunit neu starten", "Reiniciar la unidad", "Redémarrer l'unité", "Riavvia l'unità", "Reiniciar a unidade", "Перезагрузить систему", "Restart radia", "Fejegység újraindítása", "Üniteyi yeniden başlat"),
    7: T("About", "Info", "Acerca de", "À propos", "Informazioni", "Sobre", "О программе", "Informacje", "Névjegy", "Hakkında"),
    8: T("Settings", "Einstellungen", "Ajustes", "Réglages", "Impostazioni", "Definições", "Настройки", "Ustawienia", "Beállítások", "Ayarlar"),
    9: T("Restart {app} after a change", "Nach Änderung {app} neu starten", "Tras un cambio, reinicie {app}", "Après un changement, redémarrer {app}", "Dopo una modifica riavvia {app}", "Após alterar, reinicie {app}", "После изменения перезапустите {app}", "Po zmianie uruchom ponownie {app}", "Módosítás után indítsa újra: {app}", "Değişiklikten sonra {app} yeniden başlatın"),
}
ON = T("On", "Ein", "Sí", "Activé", "On", "Ligado", "Вкл.", "Wł.", "Be", "Açık")
OFF = T("Off", "Aus", "No", "Désactivé", "Off", "Desligado", "Выкл.", "Wył.", "Ki", "Kapalı")
AUTO = T("Automatic", "Automatisch", "Automático", "Automatique", "Automatico", "Automático", "Авто", "Automatycznie", "Automatikus", "Otomatik")
PHONE = T("Phone", "Telefon", "Teléfono", "Téléphone", "Telefono", "Telefone", "Телефон", "Telefon", "Telefon", "Telefon")
SAME = lambda t: (t,) * len(LANGS)
# rows with a value: "<row>: <value>"
ROWS = [
    (T("Directions in cluster", "Navigation im Kombi", "Indicaciones en el cuadro", "Guidage au combiné", "Indicazioni nel quadro", "Direções no painel", "Маршрут на приборах", "Wskazówki na zegarach", "Útvonal a műszerfalon", "Göstergede yol tarifi"),
     [OFF, AUTO, SAME("6WA"), SAME("6WB")]),
    (SAME("MENU, MEDIA, TEL, NAV"), [PHONE, SAME("iDrive")]),
    (T("Connection", "Verbindung", "Conexión", "Connexion", "Connessione", "Ligação", "Подключение", "Połączenie", "Kapcsolat", "Bağlantı"),
     [T("Wireless", "Drahtlos", "Inalámbrica", "Sans fil", "Wireless", "Sem fios", "Без провода", "Bezprzewodowe", "Vezeték nélkül", "Kablosuz"),
      T("Wired (USB)", "Kabel (USB)", "Cable (USB)", "Câble (USB)", "Cavo (USB)", "Cabo (USB)", "Кабель (USB)", "Kabel (USB)", "Kábel (USB)", "Kablo (USB)"),
      T("Wi-Fi adapter (USB)", "WLAN-Adapter (USB)", "Adaptador Wi-Fi (USB)", "Adaptateur Wi-Fi (USB)", "Adattatore Wi-Fi (USB)", "Adaptador Wi-Fi (USB)", "Wi-Fi адаптер (USB)", "Adapter Wi-Fi (USB)", "Wi-Fi adapter (USB)", "Wi-Fi adaptörü (USB)")]),
    (T("Sound and calls", "Ton und Anrufe", "Sonido y llamadas", "Son et appels", "Audio e chiamate", "Som e chamadas", "Звук и звонки", "Dźwięk i rozmowy", "Hang és hívások", "Ses ve aramalar"),
     [SAME("CarPlay"), SAME("Bluetooth")]),
    (T("Speed limit in cluster", "Tempolimit im Kombi", "Límite de velocidad en el cuadro", "Limitation au combiné", "Limite nel quadro", "Limite de velocidade no painel", "Ограничение на приборах", "Limit prędkości na zegarach", "Sebességhatár a műszerfalon", "Göstergede hız sınırı"),
     [ON, OFF]),
    (T("Driver's side", "Fahrerseite", "Lado del conductor", "Côté conducteur", "Lato guida", "Lado do condutor", "Сторона водителя", "Strona kierowcy", "Vezető oldala", "Sürücü tarafı"),
     [T("Left", "Links", "Izquierda", "Gauche", "Sinistra", "Esquerda", "Слева", "Lewa", "Bal", "Sol"),
      T("Right", "Rechts", "Derecha", "Droite", "Destra", "Direita", "Справа", "Prawa", "Jobb", "Sağ")]),
    (T("Car brand", "Automarke", "Marca del coche", "Marque", "Marca dell'auto", "Marca do carro", "Марка", "Marka auta", "Autómárka", "Araç markası"),
     [SAME("BMW"), SAME("MINI"), SAME("Rolls-Royce")]),
    (T("Picture size", "Bildgröße", "Tamaño de imagen", "Taille de l'image", "Dimensione immagine", "Tamanho da imagem", "Размер картинки", "Rozmiar obrazu", "Képméret", "Görüntü boyutu"),
     [T("Smallest", "Sehr klein", "Mínimo", "Minimale", "Minima", "Mínimo", "Самый мелкий", "Najmniejszy", "Legkisebb", "En küçük"),
      T("Small", "Klein", "Pequeño", "Petite", "Piccola", "Pequeno", "Мелкий", "Mały", "Kicsi", "Küçük"),
      T("Medium", "Mittel", "Mediano", "Moyenne", "Media", "Médio", "Средний", "Średni", "Közepes", "Orta"),
      T("Normal", "Normal", "Normal", "Normale", "Normale", "Normal", "Обычный", "Normalny", "Normál", "Normal"),
      T("Large", "Groß", "Grande", "Grande", "Grande", "Grande", "Крупный", "Duży", "Nagy", "Büyük")]),
    (T("Day / night", "Tag / Nacht", "Día / noche", "Jour / nuit", "Giorno / notte", "Dia / noite", "День / ночь", "Dzień / noc", "Nappal / éjszaka", "Gündüz / gece"),
     [AUTO, T("Day", "Tag", "Día", "Jour", "Giorno", "Dia", "День", "Dzień", "Nappal", "Gündüz"),
      T("Night", "Nacht", "Noche", "Nuit", "Notte", "Noite", "Ночь", "Noc", "Éjszaka", "Gece")]),
    (T("Phone to front", "Telefon in den Vordergrund", "Mostrar el teléfono", "Afficher le téléphone", "Telefono in primo piano", "Mostrar o telefone", "Показывать телефон", "Pokazuj telefon", "Telefon előtérben", "Telefonu öne getir"),
     [T("Always", "Immer", "Siempre", "Toujours", "Sempre", "Sempre", "Всегда", "Zawsze", "Mindig", "Her zaman"),
      T("At start", "Beim Start", "Al inicio", "Au démarrage", "All'avvio", "No início", "При запуске", "Przy starcie", "Induláskor", "Başlangıçta"),
      T("Never", "Nie", "Nunca", "Jamais", "Mai", "Nunca", "Никогда", "Nigdy", "Soha", "Asla")]),
    (T("Voice button held", "Sprachtaste gehalten", "Botón de voz mantenido", "Bouton vocal maintenu", "Tasto voce tenuto", "Botão de voz mantido", "Удержание кнопки голоса", "Przytrzymany przycisk głosu", "Hanggomb nyomva tartva", "Ses tuşu basılı"),
     [PHONE, T("Car", "Auto", "Coche", "Voiture", "Auto", "Carro", "Машина", "Auto", "Autó", "Araç")]),
    (T("Arrival time", "Ankunftszeit", "Hora de llegada", "Heure d'arrivée", "Ora di arrivo", "Hora de chegada", "Время прибытия", "Czas przyjazdu", "Érkezési idő", "Varış saati"),
     [ON, OFF]),
    (T("Song in cluster", "Musiktitel im Kombi", "Canción en el cuadro", "Titre au combiné", "Brano nel quadro", "Música no painel", "Песня на приборах", "Utwór na zegarach", "Zeneszám a műszerfalon", "Göstergede şarkı"),
     [ON, OFF]),
    (T("CarPlay calls in car", "CarPlay-Anrufe im Auto", "Llamadas de CarPlay en el coche", "Appels CarPlay dans la voiture", "Chiamate CarPlay in auto", "Chamadas CarPlay no carro", "Звонки CarPlay в машине", "Rozmowy CarPlay w aucie", "CarPlay-hívások az autóban", "CarPlay aramaları araçta"),
     [ON, OFF]),
    (T("MINI screen", "MINI-Bildschirm", "Pantalla MINI", "Écran MINI", "Schermo MINI", "Ecrã MINI", "Экран MINI", "Ekran MINI", "MINI képernyő", "MINI ekranı"),
     [ON, OFF]),
    (T("Volume bar", "Lautstärkeanzeige", "Barra de volumen", "Barre de volume", "Barra del volume", "Barra de volume", "Шкала громкости", "Pasek głośności", "Hangerősáv", "Ses çubuğu"),
     [ON, OFF]),
    (T("MENU double press", "MENU doppelt drücken", "Doble pulsación de MENU", "Double appui sur MENU", "Doppia pressione di MENU", "Toque duplo em MENU", "Двойное нажатие MENU", "Podwójne naciśnięcie MENU", "MENU dupla nyomása", "MENU çift basma"),
     [ON, OFF]),
    (T("Car position and speed", "Autoposition und Tempo", "Posición y velocidad del coche", "Position et vitesse de la voiture", "Posizione e velocità dell'auto", "Posição e velocidade do carro", "Место и скорость машины", "Pozycja i prędkość auta", "Az autó helye és sebessége", "Aracın konumu ve hızı"),
     [ON, OFF]),
    (T("Waze street names", "Straßennamen von Waze", "Nombres de calles de Waze", "Noms de rues de Waze", "Nomi delle vie di Waze", "Nomes de ruas do Waze", "Названия улиц Waze", "Nazwy ulic z Waze", "Waze utcanevek", "Waze sokak adları"),
     [ON, OFF]),
    (T("Faster start (test)", "Schnellerer Start (Test)", "Inicio más rápido (prueba)", "Démarrage plus rapide (essai)", "Avvio più rapido (prova)", "Início mais rápido (teste)", "Быстрый запуск (тест)", "Szybszy start (test)", "Gyorsabb indulás (teszt)", "Daha hızlı başlatma (test)"),
     [ON, OFF]),
    (T("Touchpad (test)", "Touchpad (Test)", "Panel táctil (prueba)", "Pavé tactile (essai)", "Touchpad (prova)", "Painel tátil (teste)", "Тачпад (тест)", "Touchpad (test)", "Érintőpad (teszt)", "Dokunmatik yüzey (test)"),
     [ON, OFF]),
]
# the status line
STATUS = [
    T("{app} is off", "{app} ist aus", "{app} está apagado", "{app} est arrêté", "{app} è spento", "{app} está desligado", "{app}: выключено", "{app}: wyłączone", "{app}: kikapcsolva", "{app} kapalı"),
    T("Starting...", "Wird gestartet...", "Iniciando...", "Démarrage...", "Avvio...", "A iniciar...", "Запуск...", "Uruchamianie...", "Indítás...", "Başlatılıyor..."),
    T("Stopping...", "Wird beendet...", "Deteniendo...", "Arrêt...", "Arresto...", "A parar...", "Остановка...", "Zatrzymywanie...", "Leállítás...", "Durduruluyor..."),
    T("Waiting: {other} is in use", "Wartet: {other} läuft", "En espera: {other} en uso", "En attente : {other} est utilisé", "In attesa: {other} è in uso", "Em espera: {other} em uso", "Ожидание: используется {other}", "Czeka: używane jest {other}", "Vár: {other} használatban", "Bekliyor: {other} kullanımda"),
    T("iPhone connected", "iPhone verbunden", "iPhone conectado", "iPhone connecté", "iPhone connesso", "iPhone ligado", "iPhone подключён", "iPhone połączony", "iPhone csatlakoztatva", "iPhone bağlı"),
    T("Waiting for the iPhone", "Wartet auf das iPhone", "Esperando al iPhone", "En attente de l'iPhone", "In attesa dell'iPhone", "À espera do iPhone", "Ожидание iPhone", "Czeka na iPhone", "Várakozás az iPhone-ra", "iPhone bekleniyor"),
    T("Tap Trust on the iPhone", "Am iPhone auf Vertrauen tippen", "Toque Confiar en el iPhone", "Touchez Se fier sur l'iPhone", "Tocca Autorizza sull'iPhone", "Toque em Confiar no iPhone", "Нажмите «Доверять» на iPhone", "Stuknij Zaufaj na iPhonie", "Koppintson a Megbízom gombra", "iPhone'da Güven'e dokunun"),
    T("Plug in the iPhone", "iPhone anschließen", "Conecte el iPhone", "Branchez l'iPhone", "Collega l'iPhone", "Ligue o iPhone", "Подключите iPhone", "Podłącz iPhone", "Csatlakoztassa az iPhone-t", "iPhone'u takın"),
    T("Phone connected", "Telefon verbunden", "Teléfono conectado", "Téléphone connecté", "Telefono connesso", "Telefone ligado", "Телефон подключён", "Telefon połączony", "Telefon csatlakoztatva", "Telefon bağlı"),
    T("The phone is connecting...", "Telefon verbindet sich...", "El teléfono se conecta...", "Le téléphone se connecte...", "Il telefono si connette...", "O telefone está a ligar...", "Телефон подключается...", "Telefon łączy się...", "A telefon csatlakozik...", "Telefon bağlanıyor..."),
    T("Plug in the phone", "Telefon anschließen", "Conecte el teléfono", "Branchez le téléphone", "Collega il telefono", "Ligue o telefone", "Подключите телефон", "Podłącz telefon", "Csatlakoztassa a telefont", "Telefonu takın"),
    T("Waiting for the phone", "Wartet auf das Telefon", "Esperando al teléfono", "En attente du téléphone", "In attesa del telefono", "À espera do telefone", "Ожидание телефона", "Czeka na telefon", "Várakozás a telefonra", "Telefon bekleniyor"),
    T("Not installed in this folder", "In diesem Ordner nicht installiert", "No instalado en esta carpeta", "Pas installé dans ce dossier", "Non installato in questa cartella", "Não instalado nesta pasta", "Не установлено в этой папке", "Nie zainstalowano w tym folderze", "Nincs telepítve ebbe a mappába", "Bu klasörde kurulu değil"),
    T("Not started: 3 quick restarts in a row", "Nicht gestartet: 3 Neustarts in Folge", "No iniciado: 3 reinicios seguidos", "Non démarré : 3 redémarrages rapides", "Non avviato: 3 riavvii di fila", "Não iniciado: 3 reinícios seguidos", "Не запущено: 3 перезагрузки подряд", "Nie uruchomiono: 3 szybkie restarty", "Nem indult: 3 gyors újraindulás", "Başlatılmadı: art arda 3 yeniden başlatma"),
    T("{other} is in use: stop it first", "{other} läuft: erst beenden", "{other} en uso: deténgalo primero", "{other} est utilisé : arrêtez-le d'abord", "{other} è in uso: prima fermalo", "{other} em uso: pare-o primeiro", "Используется {other}: сначала остановите", "Używane jest {other}: najpierw zatrzymaj", "{other} használatban: előbb állítsa le", "{other} kullanımda: önce durdurun"),
    T("Press Restart {app} to switch", "Zum Wechseln {app} neu starten", "Para cambiar, reinicie {app}", "Pour changer, redémarrez {app}", "Per cambiare riavvia {app}", "Para mudar, reinicie {app}", "Чтобы сменить, перезапустите {app}", "Aby zmienić, uruchom ponownie {app}", "A váltáshoz indítsa újra: {app}", "Değiştirmek için {app} yeniden başlatın"),
    T("Press Reboot again to restart the head unit", "Zum Neustart noch einmal drücken", "Pulse otra vez para reiniciar", "Appuyez encore pour redémarrer", "Premi di nuovo per riavviare", "Prima outra vez para reiniciar", "Нажмите ещё раз для перезагрузки", "Naciśnij ponownie, aby zrestartować", "Nyomja meg újra az újraindításhoz", "Yeniden başlatmak için tekrar basın"),
    T("Restarting the head unit...", "Headunit startet neu...", "Reiniciando la unidad...", "Redémarrage de l'unité...", "Riavvio dell'unità...", "A reiniciar a unidade...", "Перезагрузка системы...", "Restart radia...", "Fejegység újraindul...", "Ünite yeniden başlatılıyor..."),
    T("No reboot: put the car in P first", "Kein Neustart: erst P einlegen", "Sin reinicio: ponga primero la P", "Pas de redémarrage : passez d'abord en P", "Nessun riavvio: prima metti in P", "Sem reinício: ponha primeiro em P", "Сначала включите P", "Brak restartu: najpierw włącz P", "Nincs újraindítás: előbb P állás", "Önce vitesi P'ye alın"),
    T("Not possible with this iDrive software", "Mit dieser iDrive-Software nicht möglich", "No es posible con este iDrive", "Impossible avec ce logiciel iDrive", "Non possibile con questo iDrive", "Não é possível com este iDrive", "Невозможно с этой версией iDrive", "Niemożliwe z tą wersją iDrive", "Ezzel az iDrive-val nem lehetséges", "Bu iDrive yazılımıyla mümkün değil"),
    # what the connection is doing: as cp_step() and aaStep() have it in the programs
    T("CarPlay: connecting to the iPhone", "CarPlay: iPhone wird verbunden", "CarPlay: conectando con el iPhone", "CarPlay : connexion à l'iPhone", "CarPlay: connessione all'iPhone", "CarPlay: a ligar ao iPhone", "CarPlay: подключение к iPhone", "CarPlay: łączenie z iPhonem", "CarPlay: kapcsolódás az iPhone-hoz", "CarPlay: iPhone'a bağlanıyor"),
    T("CarPlay: the iPhone checks the car", "CarPlay: iPhone prüft das Auto", "CarPlay: el iPhone comprueba el coche", "CarPlay : l'iPhone vérifie la voiture", "CarPlay: l'iPhone verifica l'auto", "CarPlay: o iPhone verifica o carro", "CarPlay: iPhone проверяет машину", "CarPlay: iPhone sprawdza auto", "CarPlay: az iPhone ellenőrzi az autót", "CarPlay: iPhone aracı denetliyor"),
    T("CarPlay: the iPhone joins the Wi-Fi", "CarPlay: WLAN wird verbunden", "CarPlay: el iPhone entra en la Wi-Fi", "CarPlay : l'iPhone rejoint le Wi-Fi", "CarPlay: l'iPhone entra nel Wi-Fi", "CarPlay: o iPhone entra no Wi-Fi", "CarPlay: iPhone входит в Wi-Fi", "CarPlay: iPhone łączy się z Wi-Fi", "CarPlay: az iPhone a Wi-Fi-re csatlakozik", "CarPlay: iPhone Wi-Fi'ye giriyor"),
    T("CarPlay: waiting for the iPhone", "CarPlay: wartet auf das iPhone", "CarPlay: esperando al iPhone", "CarPlay : en attente de l'iPhone", "CarPlay: in attesa dell'iPhone", "CarPlay: à espera do iPhone", "CarPlay: ожидание iPhone", "CarPlay: czeka na iPhone", "CarPlay: várakozás az iPhone-ra", "CarPlay: iPhone bekleniyor"),
    T("CarPlay: preparing for the first use", "CarPlay: erste Einrichtung", "CarPlay: preparando el primer uso", "CarPlay : première utilisation", "CarPlay: preparazione al primo uso", "CarPlay: a preparar o primeiro uso", "CarPlay: первая настройка", "CarPlay: pierwsze użycie", "CarPlay: első használat előkészítése", "CarPlay: ilk kullanım hazırlanıyor"),
    T("CarPlay: securing the connection", "CarPlay: Verbindung wird gesichert", "CarPlay: asegurando la conexión", "CarPlay : sécurisation", "CarPlay: protezione della connessione", "CarPlay: a proteger a ligação", "CarPlay: защита соединения", "CarPlay: zabezpieczanie połączenia", "CarPlay: kapcsolat biztosítása", "CarPlay: bağlantı güvenceye alınıyor"),
    T("CarPlay: waiting for the picture", "CarPlay: wartet auf das Bild", "CarPlay: esperando la imagen", "CarPlay : en attente de l'image", "CarPlay: in attesa dell'immagine", "CarPlay: à espera da imagem", "CarPlay: ожидание картинки", "CarPlay: czeka na obraz", "CarPlay: várakozás a képre", "CarPlay: görüntü bekleniyor"),
    T("Android Auto: phone found", "Android Auto: Telefon gefunden", "Android Auto: teléfono encontrado", "Android Auto : téléphone trouvé", "Android Auto: telefono trovato", "Android Auto: telefone encontrado", "Android Auto: телефон найден", "Android Auto: znaleziono telefon", "Android Auto: telefon megvan", "Android Auto: telefon bulundu"),
    T("Android Auto: the phone joins the Wi-Fi", "Android Auto: WLAN wird verbunden", "Android Auto: el teléfono entra en la Wi-Fi", "Android Auto : le téléphone rejoint le Wi-Fi", "Android Auto: il telefono entra nel Wi-Fi", "Android Auto: o telefone entra no Wi-Fi", "Android Auto: телефон входит в Wi-Fi", "Android Auto: telefon łączy się z Wi-Fi", "Android Auto: a telefon Wi-Fi-re csatlakozik", "Android Auto: telefon Wi-Fi'ye giriyor"),
    T("Android Auto: connecting", "Android Auto: wird verbunden", "Android Auto: conectando", "Android Auto : connexion", "Android Auto: connessione", "Android Auto: a ligar", "Android Auto: подключение", "Android Auto: łączenie", "Android Auto: kapcsolódás", "Android Auto: bağlanıyor"),
    T("Android Auto: securing the connection", "Android Auto: Verbindung wird gesichert", "Android Auto: asegurando la conexión", "Android Auto : sécurisation", "Android Auto: protezione della connessione", "Android Auto: a proteger a ligação", "Android Auto: защита соединения", "Android Auto: zabezpieczanie połączenia", "Android Auto: kapcsolat biztosítása", "Android Auto: bağlantı güvenceye alınıyor"),
    T("Android Auto: this phone is not accepted", "Android Auto: Telefon nicht akzeptiert", "Android Auto: teléfono no aceptado", "Android Auto : téléphone non accepté", "Android Auto: telefono non accettato", "Android Auto: telefone não aceite", "Android Auto: телефон не принят", "Android Auto: telefon nieakceptowany", "Android Auto: telefon nem elfogadott", "Android Auto: telefon kabul edilmedi"),
    T("Android Auto: setting up", "Android Auto: wird eingerichtet", "Android Auto: configurando", "Android Auto : configuration", "Android Auto: configurazione", "Android Auto: a configurar", "Android Auto: настройка", "Android Auto: konfiguracja", "Android Auto: beállítás", "Android Auto: ayarlanıyor"),
    T("Waiting for the Wi-Fi adapter", "Wartet auf den WLAN-Adapter", "Esperando el adaptador Wi-Fi", "En attente de l'adaptateur Wi-Fi", "In attesa dell'adattatore Wi-Fi", "À espera do adaptador Wi-Fi", "Ожидание Wi-Fi адаптера", "Oczekiwanie na adapter Wi-Fi", "Várakozás a Wi-Fi adapterre", "Wi-Fi adaptörü bekleniyor"),
    T("No reboot now: try again later", "Kein Neustart: später erneut versuchen", "Sin reinicio: inténtelo más tarde", "Pas de redémarrage : réessayez plus tard", "Nessun riavvio: riprova più tardi", "Sem reinício: tente mais tarde", "Сейчас нельзя: попробуйте позже", "Brak restartu: spróbuj później", "Most nem: próbálja később", "Şimdi olmaz: sonra tekrar deneyin"),
    T("Unplug the phone and plug it in again", "Telefon ab- und wieder anstecken", "Desconecte y conecte el teléfono", "Débranchez et rebranchez le téléphone", "Scollega e ricollega il telefono", "Desligue e volte a ligar o telefone", "Отключите и снова подключите телефон", "Odłącz i podłącz telefon ponownie", "Húzza ki és dugja vissza a telefont", "Telefonu çıkarıp yeniden takın"),
]
FIRST_STATUS, FIRST_ROW, PER_ROW = 100, 200, 10


def changing():
    """The texts the app sets while it runs: number -> texts."""
    out = {FIRST_STATUS + i: t for i, t in enumerate(STATUS)}
    for r, (row, values) in enumerate(ROWS):
        assert len(values) <= PER_ROW
        for v, value in enumerate(values):
            out[FIRST_ROW + r * PER_ROW + v] = tuple("%s: %s" % (a, b) for a, b in zip(row, value))
    assert max(out) < 1000 and FIRST_STATUS + len(STATUS) <= FIRST_ROW
    return out


def header():
    return ("// Made by menu_texts.py: do not edit. The texts the menu app sets while it runs: number (bmw::TextID) and English.\n" +
            "".join('{%d, "%s"},\n' % (i, t[0]) for i, t in sorted(changing().items())))


if __name__ == "__main__":
    with open(os.path.join(HERE, "menu_texts.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write(header())

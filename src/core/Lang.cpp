#include "core/Lang.h"

#include <QHash>
#include <array>

namespace {
struct Row {
    const char *en, *pl, *de, *es, *it, *fr;
};

const Row rows[] = {
    {"Play", "Odtwarzaj", "Wiedergabe", "Reproducir", "Riproduci", "Lecture"},
    {"Stop", "Stop", "Stopp", "Detener", "Stop", "Arrêt"},
    {"Pause", "Pauza", "Pause", "Pausa", "Pausa", "Pause"},
    {"Back 5 s", "Wstecz 5 s", "5 s zurück", "Atrás 5 s", "Indietro 5 s", "Recul 5 s"},
    {"Fwd 5 s", "Naprzód 5 s", "5 s vor", "Avance 5 s", "Avanti 5 s", "Avance 5 s"},
    {"Previous", "Poprzedni", "Zurück", "Anterior", "Precedente", "Précédent"},
    {"Next", "Następny", "Weiter", "Siguiente", "Successivo", "Suivant"},
    {"Loop: list", "Pętla: lista", "Schleife: Liste", "Bucle: lista", "Loop: lista", "Boucle : liste"},
    {"Loop: file", "Pętla: plik", "Schleife: Datei", "Bucle: archivo", "Loop: file", "Boucle : fichier"},
    {"Loop off", "Bez pętli", "Ohne Schleife", "Sin bucle", "Senza loop", "Sans boucle"},
    {"Volume", "Głośność", "Lautstärke", "Volumen", "Volume", "Volume"},
    {"Louder", "Głośniej", "Lauter", "Subir", "Più forte", "Plus fort"},
    {"Quieter", "Ciszej", "Leiser", "Bajar", "Più piano", "Moins fort"},
    {"Mute", "Wycisz", "Stumm", "Silencio", "Muto", "Muet"},
    {"Playlist", "Playlista", "Playlist", "Lista", "Playlist", "Liste"},
    {"Colour", "Kolor", "Farbe", "Color", "Colore", "Couleur"},
    {"Geometry", "Geometria", "Geometrie", "Geometría", "Geometria", "Géométrie"},
    {"Full screen", "Pełny ekran", "Vollbild", "Pantalla", "Schermo intero", "Plein écran"},
    {"Hide", "Ukryj", "Ausblenden", "Ocultar", "Nascondi", "Masquer"},
    {"Quit", "Zakończ", "Beenden", "Salir", "Esci", "Quitter"},
    {"Add files", "Dodaj pliki", "Dateien hinzufügen", "Añadir archivos", "Aggiungi file", "Ajouter des fichiers"},
    {"Add folder", "Dodaj folder", "Ordner hinzufügen", "Añadir carpeta", "Aggiungi cartella", "Ajouter un dossier"},
    {"Remove from list", "Usuń z listy", "Aus Liste entfernen", "Quitar de la lista", "Rimuovi dalla lista",
     "Retirer de la liste"},
    {"Clear list", "Wyczyść listę", "Liste leeren", "Vaciar lista", "Svuota lista", "Vider la liste"},
    {"Set as default player", "Ustaw jako domyślny", "Als Standard festlegen", "Usar como predeterminado",
     "Imposta come predefinito", "Définir par défaut"},
    {"Monitor", "Monitor", "Monitor", "Monitor", "Monitor", "Écran"},
    {"Move the picture here", "Przenieś obraz tutaj", "Bild hierher verschieben", "Mover la imagen aquí",
     "Sposta l'immagine qui", "Afficher l'image ici"},
    {"Open", "Otwórz", "Öffnen", "Abrir", "Apri", "Ouvrir"},
    {"Reset", "Reset", "Zurück", "Restab.", "Reset", "Réinit."},
    {"Supported files", "Obsługiwane pliki", "Unterstützte Dateien", "Archivos compatibles", "File supportati",
     "Fichiers pris en charge"},
    {"Playlists", "Playlisty", "Playlists", "Listas de reproducción", "Playlist", "Listes de lecture"},
    {"Corner pin", "Narożniki (corner pin)", "Eckpunkte", "Esquinas", "Angoli", "Coins"},
    {"Picture settings", "Ustawienia obrazu", "Bildeinstellungen", "Ajustes de imagen", "Impostazioni immagine",
     "Réglages de l'image"},
    {"Close", "Zamknij", "Schließen", "Cerrar", "Chiudi", "Fermer"},
    {"Open a file or a playlist", "Otwórz plik lub playlistę", "Datei oder Playlist öffnen", "Abrir un archivo o una lista", "Apri un file o una playlist", "Ouvrir un fichier ou une liste"},
    {"Stop and go back to the start of the file", "Zatrzymaj i wróć na początek pliku", "Anhalten und zum Anfang der Datei", "Detener y volver al principio del archivo", "Ferma e torna all'inizio del file", "Arrêter et revenir au début du fichier"},
    {"Go on playing", "Odtwarzaj dalej", "Weiter abspielen", "Seguir reproduciendo", "Continua la riproduzione", "Reprendre la lecture"},
    {"Play from the start of the file", "Odtwarzaj od początku pliku", "Ab Anfang der Datei abspielen", "Reproducir desde el principio del archivo", "Riproduci dall'inizio del file", "Lire depuis le début du fichier"},
    {"Freeze the picture; press again to go on", "Zamraża obraz; ponowne naciśnięcie wznawia", "Bild anhalten; erneut drücken zum Fortsetzen", "Congela la imagen; pulsa otra vez para seguir", "Blocca l'immagine; premi di nuovo per continuare", "Fige l'image ; appuyez à nouveau pour reprendre"},
    {"Previous file on the list", "Poprzedni plik z listy", "Vorherige Datei der Liste", "Archivo anterior de la lista", "File precedente della lista", "Fichier précédent de la liste"},
    {"Next file on the list", "Następny plik z listy", "Nächste Datei der Liste", "Archivo siguiente de la lista", "File successivo della lista", "Fichier suivant de la liste"},
    {"Click to change: the whole list, one file, no loop", "Kliknij, aby zmienić: cała lista, jeden plik, bez pętli", "Klicken zum Wechseln: ganze Liste, eine Datei, ohne Schleife", "Clic para cambiar: toda la lista, un archivo, sin bucle", "Clic per cambiare: tutta la lista, un file, senza loop", "Cliquer pour changer : toute la liste, un fichier, sans boucle"},
    {"Add, remove and reorder files", "Dodawanie, usuwanie i kolejność plików", "Dateien hinzufügen, entfernen und ordnen", "Añadir, quitar y ordenar archivos", "Aggiungi, rimuovi e riordina i file", "Ajouter, retirer et réordonner les fichiers"},
    {"Black and white point, gamma, contrast, saturation", "Punkt czerni i bieli, gamma, kontrast, nasycenie", "Schwarz- und Weißpunkt, Gamma, Kontrast, Sättigung", "Puntos negro y blanco, gamma, contraste, saturación", "Punto di nero e di bianco, gamma, contrasto, saturazione", "Points noir et blanc, gamma, contraste, saturation"},
    {"Keystone (corner pin), rotation, mirroring, cropping", "Keystone (narożniki), obrót, odbicia, kadrowanie", "Keystone (Eckpunkte), Drehen, Spiegeln, Beschnitt", "Keystone (esquinas), giro, volteo, recorte", "Keystone (angoli), rotazione, riflessione, ritaglio", "Keystone (coins), rotation, miroir, rognage"},
    {"Full screen or a window", "Pełny ekran albo okno", "Vollbild oder Fenster", "Pantalla completa o ventana", "Schermo intero o finestra", "Plein écran ou fenêtre"},
    {"Hide all controls; Tab or a double click brings them back", "Ukrywa całe sterowanie; Tab lub dwuklik je przywraca", "Blendet alles aus; Tab oder Doppelklick holt es zurück", "Oculta los controles; Tab o doble clic los devuelve", "Nasconde i comandi; Tab o doppio clic li riporta", "Masque les commandes ; Tab ou double clic les rappelle"},
    {"Play this file from the current moment", "Ten plik będzie odtwarzany od tego miejsca", "Diese Datei ab dieser Stelle abspielen", "Reproducir este archivo desde este momento", "Riproduci questo file da questo punto", "Lire ce fichier à partir de cet instant"},
    {"End this file at the current moment", "Ten plik będzie się kończył w tym miejscu", "Diese Datei an dieser Stelle beenden", "Terminar este archivo en este momento", "Termina questo file in questo punto", "Terminer ce fichier à cet instant"},
    {"Play the whole file again", "Znowu odtwarzaj cały plik", "Wieder die ganze Datei abspielen", "Volver a reproducir el archivo entero", "Riproduci di nuovo tutto il file", "Relire le fichier en entier"},
    {"Now and every time, without asking", "Teraz i za każdym razem, bez pytania", "Jetzt und jedes Mal, ohne Nachfrage", "Ahora y siempre, sin preguntar", "Ora e ogni volta, senza chiedere", "Maintenant et à chaque fois, sans demander"},
    {"Darker tones than this turn black", "Tony ciemniejsze niż ta wartość stają się czarne", "Dunklere Töne als dieser Wert werden schwarz", "Los tonos más oscuros que esto se vuelven negros", "I toni più scuri di questo diventano neri", "Les tons plus sombres deviennent noirs"},
    {"Lighter tones than this turn white", "Tony jaśniejsze niż ta wartość stają się białe", "Hellere Töne als dieser Wert werden weiß", "Los tonos más claros que esto se vuelven blancos", "I toni più chiari di questo diventano bianchi", "Les tons plus clairs deviennent blancs"},
    {"Brightness of the mid tones", "Jasność tonów pośrednich", "Helligkeit der Mitteltöne", "Brillo de los tonos medios", "Luminosità dei toni medi", "Luminosité des tons moyens"},
    {"Inside: the whole picture, with black bars.\nFill: no bars, the edges are cut.\nStretch: proportions are ignored.", "Zmieść: cały obraz, z czarnymi pasami.\nWypełnij: bez pasów, brzegi są ucięte.\nRozciągnij: bez zachowania proporcji.", "Einpassen: ganzes Bild, mit schwarzen Balken.\nAusfüllen: ohne Balken, Ränder beschnitten.\nStrecken: ohne Seitenverhältnis.", "Ajustar: imagen entera, con franjas negras.\nRellenar: sin franjas, bordes recortados.\nEstirar: sin respetar las proporciones.", "Adatta: immagine intera, con bande nere.\nRiempi: senza bande, bordi tagliati.\nAllunga: senza rispettare le proporzioni.", "Ajuster : image entière, avec bandes noires.\nRemplir : sans bandes, bords coupés.\nÉtirer : proportions ignorées."},
    {"How pixels are calculated when the picture is scaled or distorted", "Jak liczone są piksele przy skalowaniu i zniekształcaniu obrazu", "Wie Pixel beim Skalieren und Verzerren berechnet werden", "Cómo se calculan los píxeles al escalar o deformar", "Come si calcolano i pixel quando l'immagine è scalata o deformata", "Calcul des pixels quand l'image est mise à l'échelle ou déformée"},
    {"Smoother slanted edges; more work for the graphics card", "Gładsze ukośne krawędzie; większe obciążenie karty graficznej", "Glattere schräge Kanten; mehr Arbeit für die Grafikkarte", "Bordes inclinados más suaves; más carga para la gráfica", "Bordi obliqui più morbidi; più lavoro per la scheda grafica", "Bords obliques plus lisses ; plus de travail pour la carte graphique"},
    {"Lines on the output through the corner being moved and the corners of the picture", "Linie na wyjściu przez przesuwany narożnik i przez narożniki obrazu", "Linien auf der Ausgabe durch die bewegte Ecke und die Ecken des Bildes", "Líneas en la salida por la esquina que se mueve y por las esquinas de la imagen", "Linee sull'uscita per l'angolo spostato e per gli angoli dell'immagine", "Lignes sur la sortie par le coin déplacé et les coins de l'image"},
    {"Colour of the dragged corner", "Kolor przesuwanego narożnika", "Farbe der gezogenen Ecke", "Color de la esquina arrastrada", "Colore dell'angolo trascinato", "Couleur du coin déplacé"},
    {"Colour of the picture corners", "Kolor narożników obrazu", "Farbe der Bildecken", "Color de las esquinas de la imagen", "Colore degli angoli dell'immagine", "Couleur des coins de l'image"},
    {"Another colour", "Inny kolor", "Andere Farbe", "Otro color", "Altro colore", "Autre couleur"},
    {"Crosshair line width", "Grubość linii celownika", "Linienstärke des Fadenkreuzes", "Grosor de las líneas de la cruz", "Spessore delle linee del mirino", "Épaisseur des lignes du réticule"},
    {"The crosshair takes the corner nearest to the mouse.\nDrag anywhere to move it; the arrow keys move it by 1 px.", "Kursor łapie najbliższy narożnik.\nCiągnij w dowolnym miejscu; strzałki przesuwają o 1 px.", "Das Fadenkreuz fasst die Ecke, die der Maus am nächsten ist.\nÜberall ziehen; Pfeiltasten bewegen um 1 px.", "La retícula toma la esquina más cercana al ratón.\nArrastra en cualquier punto; las flechas mueven 1 px.", "Il mirino prende l'angolo più vicino al mouse.\nTrascina ovunque; le frecce spostano di 1 px.", "Le réticule saisit le coin le plus proche de la souris.\nFaites glisser n'importe où ; les flèches déplacent de 1 px."},
    {"Position of this corner in output pixels; Enter applies.", "Położenie narożnika w pikselach ekranu; Enter zatwierdza.", "Lage der Ecke in Bildschirmpixeln; Enter übernimmt.", "Posición de la esquina en píxeles de salida; Intro aplica.", "Posizione dell'angolo in pixel di uscita; Invio applica.", "Position du coin en pixels de sortie ; Entrée valide."},
    {"Adds everything in a folder, subfolders too", "Dodaje wszystko z folderu, także z podfolderów", "Fügt alles aus einem Ordner hinzu, auch aus Unterordnern", "Añade todo lo de una carpeta, también subcarpetas", "Aggiunge tutto il contenuto di una cartella, anche le sottocartelle", "Ajoute tout le contenu d'un dossier, sous-dossiers compris"},
    {"Removes the ticked or highlighted files from the list, not from the disk", "Usuwa zaznaczone pliki z listy, nie z dysku", "Entfernt die markierten Dateien aus der Liste, nicht von der Festplatte", "Quita de la lista los archivos marcados, no del disco", "Toglie dalla lista i file selezionati, non dal disco", "Retire de la liste les fichiers cochés, pas du disque"},
    {"Empties the list; the files stay on the disk", "Opróżnia listę; pliki zostają na dysku", "Leert die Liste; die Dateien bleiben erhalten", "Vacía la lista; los archivos siguen en el disco", "Svuota la lista; i file restano sul disco", "Vide la liste ; les fichiers restent sur le disque"},
    {"Replaces the current list", "Zastępuje bieżącą listę", "Ersetzt die aktuelle Liste", "Sustituye la lista actual", "Sostituisce la lista attuale", "Remplace la liste actuelle"},
    {"Registers WallPlayer and opens Windows settings, where you choose it", "Rejestruje WallPlayera i otwiera ustawienia Windows, gdzie go wybierasz", "Registriert WallPlayer und öffnet die Windows-Einstellungen zur Auswahl", "Registra WallPlayer y abre la configuración de Windows para elegirlo", "Registra WallPlayer e apre le impostazioni di Windows per sceglierlo", "Enregistre WallPlayer et ouvre les réglages Windows pour le choisir"},
    {"Settings", "Ustawienia", "Einstellungen", "Ajustes", "Impostazioni", "Réglages"},
    {"Language", "Język", "Sprache", "Idioma", "Lingua", "Langue"},
    {"Ask", "Pytaj", "Nachfragen", "Preguntar", "Chiedi", "Demander"},
    {"Move the picture there", "Przenieś tam obraz", "Bild dorthin verschieben", "Mover allí la imagen", "Sposta lì l'immagine", "Y déplacer l'image"},
    {"Stay on this screen", "Zostań na tym ekranie", "Auf diesem Bildschirm bleiben", "Quedarse en esta pantalla", "Resta su questo schermo", "Rester sur cet écran"},
    {"When a second screen is found", "Gdy jest drugi ekran", "Wenn ein zweiter Bildschirm da ist", "Si hay una segunda pantalla", "Se c'è un secondo schermo", "Si un second écran est présent"},
    {"A picture stays on screen for", "Zdjęcie jest wyświetlane przez", "Ein Bild bleibt sichtbar für", "Cada imagen se muestra durante", "Ogni immagine resta per", "Une image reste affichée"},
    {"The one used last", "Ostatnio używany", "Zuletzt benutzter", "La última usada", "L'ultima usata", "Le dernier utilisé"},
    {"Browse…", "Wybierz…", "Wählen…", "Elegir…", "Sfoglia…", "Choisir…"},
    {"Clear", "Wyczyść", "Leeren", "Borrar", "Cancella", "Effacer"},
    {"Folder for file windows", "Folder okien wyboru plików", "Ordner für Dateifenster", "Carpeta de los diálogos", "Cartella delle finestre file", "Dossier des fenêtres de fichiers"},
    {"See-through control bar", "Półprzezroczysty pasek", "Durchscheinende Leiste", "Barra translúcida", "Barra traslucida", "Barre translucide"},
    {"See-through windows", "Półprzezroczyste okna", "Durchscheinende Fenster", "Ventanas translúcidas", "Finestre traslucide", "Fenêtres translucides"},
    {"Ask before closing", "Pytaj przed zamknięciem", "Vor dem Schließen fragen", "Preguntar antes de cerrar", "Chiedi prima di chiudere", "Demander avant de fermer"},
    {"At start, ask to be the default player", "Przy starcie sprawdzaj, czy to domyślny player, i pytaj", "Beim Start nach dem Standardplayer fragen", "Al iniciar, preguntar si ser el reproductor predeterminado", "All'avvio chiedi di essere il player predefinito", "Au démarrage, proposer d'être le lecteur par défaut"},
    {"File types", "Typy plików", "Dateitypen", "Tipos de archivo", "Tipi di file", "Types de fichiers"},
    {"Tick the types WallPlayer should be offered for", "Zaznacz typy, dla których Windows ma proponować WallPlayera", "Typen ankreuzen, für die WallPlayer angeboten werden soll", "Marca los tipos para los que se ofrecerá WallPlayer", "Spunta i tipi per cui proporre WallPlayer", "Cochez les types pour lesquels proposer WallPlayer"},
    {"Videos", "Filmy", "Videos", "Vídeos", "Video", "Vidéos"},
    {"Pictures", "Zdjęcia", "Bilder", "Imágenes", "Immagini", "Images"},
    {"Playlists", "Playlisty", "Playlists", "Listas", "Playlist", "Listes"},
    {"WallPlayer is not the default player now.", "WallPlayer nie jest teraz programem domyślnym.", "WallPlayer ist derzeit nicht der Standardplayer.", "WallPlayer no es ahora el reproductor predeterminado.", "WallPlayer ora non è il player predefinito.", "WallPlayer n'est pas le lecteur par défaut."},
    {"WallPlayer is now the default for:", "WallPlayer jest teraz programem domyślnym dla:", "WallPlayer ist derzeit Standard für:", "WallPlayer es ahora el predeterminado para:", "WallPlayer ora è il predefinito per:", "WallPlayer est le lecteur par défaut pour :"},
    {"WallPlayer is not the default video player. Set it now?", "WallPlayer nie jest domyślnym playerem wideo. Ustawić teraz?", "WallPlayer ist nicht der Standard-Videoplayer. Jetzt festlegen?", "WallPlayer no es el reproductor predeterminado. ¿Configurarlo ahora?", "WallPlayer non è il player predefinito. Impostarlo ora?", "WallPlayer n'est pas le lecteur vidéo par défaut. Le définir ?"},
    {"Do not ask again", "Nie pytaj więcej", "Nicht mehr fragen", "No volver a preguntar", "Non chiedere più", "Ne plus demander"},
    {"Close WallPlayer?", "Zamknąć WallPlayera?", "WallPlayer schließen?", "¿Cerrar WallPlayer?", "Chiudere WallPlayer?", "Fermer WallPlayer ?"},
    {"Scale", "Skala", "Skalierung", "Escala", "Scala", "Échelle"},
    {"Horizontal", "w poziomie", "horizontal", "horizontal", "orizzontale", "horizontale"},
    {"Vertical", "w pionie", "vertikal", "vertical", "verticale", "verticale"},
    {"Makes the picture wider or narrower around its centre", "Poszerza lub zwęża obraz względem środka", "Macht das Bild um die Mitte breiter oder schmaler", "Ensancha o estrecha la imagen desde el centro", "Allarga o stringe l'immagine attorno al centro", "Élargit ou rétrécit l'image autour du centre"},
    {"Makes the picture taller or shorter around its centre", "Zwiększa lub zmniejsza wysokość obrazu względem środka", "Macht das Bild um die Mitte höher oder niedriger", "Aumenta o reduce la altura desde el centro", "Alza o abbassa l'immagine attorno al centro", "Agrandit ou réduit la hauteur autour du centre"},
    {"Select all", "Zaznacz wszystkie", "Alle auswählen", "Seleccionar todo", "Seleziona tutto", "Tout sélectionner"},
    {"In point", "Punkt IN", "In-Punkt", "Punto IN", "Punto IN", "Point IN"},
    {"Out point", "Punkt OUT", "Out-Punkt", "Punto OUT", "Punto OUT", "Point OUT"},
    {"Clear In/Out", "Usuń IN/OUT", "IN/OUT löschen", "Borrar IN/OUT", "Cancella IN/OUT", "Effacer IN/OUT"},
    {"Save list", "Zapisz listę", "Liste speichern", "Guardar lista", "Salva lista", "Enregistrer la liste"},
    {"Load list", "Wczytaj listę", "Liste laden", "Cargar lista", "Carica lista", "Charger la liste"},
    {"Drag files or folders here", "Przeciągnij tu pliki lub foldery", "Dateien oder Ordner hierher ziehen",
     "Arrastra aquí archivos o carpetas", "Trascina qui file o cartelle", "Glissez ici des fichiers ou dossiers"},
    {"Black point", "Punkt czerni", "Schwarzpunkt", "Punto negro", "Punto di nero", "Point noir"},
    {"White point", "Punkt bieli", "Weißpunkt", "Punto blanco", "Punto di bianco", "Point blanc"},
    {"Gamma", "Gamma", "Gamma", "Gamma", "Gamma", "Gamma"},
    {"Contrast", "Kontrast", "Kontrast", "Contraste", "Contrasto", "Contraste"},
    {"Saturation", "Nasycenie", "Sättigung", "Saturación", "Saturazione", "Saturation"},
    {"Reset colour", "Resetuj kolor", "Farbe zurücksetzen", "Restablecer color", "Ripristina colore", "Réinitialiser la couleur"},
    {"Rotate 90°", "Obróć o 90°", "90° drehen", "Girar 90°", "Ruota di 90°", "Pivoter de 90°"},
    {"Flip horizontal", "Odbij w poziomie", "Horizontal spiegeln", "Voltear horizontal", "Rifletti in orizzontale",
     "Miroir horizontal"},
    {"Flip vertical", "Odbij w pionie", "Vertikal spiegeln", "Voltear vertical", "Rifletti in verticale", "Miroir vertical"},
    {"Cropping", "Kadrowanie", "Beschnitt", "Recorte", "Ritaglio", "Rognage"},
    {"From left", "z lewej", "links", "izquierda", "sinistra", "gauche"},
    {"From right", "z prawej", "rechts", "derecha", "destra", "droite"},
    {"From top", "z góry", "oben", "arriba", "alto", "haut"},
    {"From bottom", "z dołu", "unten", "abajo", "basso", "bas"},
    {"Fit: inside", "Dopasuj: zmieść", "Einpassen", "Ajustar", "Adatta", "Ajuster"},
    {"Fit: fill", "Dopasuj: wypełnij", "Ausfüllen", "Rellenar", "Riempi", "Remplir"},
    {"Fit: stretch", "Dopasuj: rozciągnij", "Strecken", "Estirar", "Allunga", "Étirer"},
    {"Smoothing", "Wygładzanie", "Glättung", "Suavizado", "Smussatura", "Lissage"},
    {"Nearest", "Najbliższy sąsiad", "Nächster Nachbar", "Vecino más próximo", "Vicino più prossimo", "Plus proche voisin"},
    {"Bilinear", "Dwuliniowe", "Bilinear", "Bilineal", "Bilineare", "Bilinéaire"},
    {"Supersampling 2×", "Supersampling 2×", "Supersampling 2×", "Supersampling 2×", "Supersampling 2×", "Suréchantillonnage 2×"},
    {"Crosshair", "Celownik", "Fadenkreuz", "Retícula", "Mirino", "Réticule"},
    {"Reset corners", "Resetuj narożniki", "Ecken zurücksetzen", "Restablecer esquinas", "Ripristina angoli", "Réinitialiser les coins"},
    {"Drag anywhere: the nearest corner moves. Arrows: 1 px, with Shift 10 px.",
     "Ciągnij w dowolnym miejscu: rusza się najbliższy narożnik. Strzałki: 1 px, z Shift 10 px.",
     "Überall ziehen: die nächste Ecke bewegt sich. Pfeiltasten: 1 px, mit Umschalt 10 px.",
     "Arrastra en cualquier punto: se mueve la esquina más cercana. Flechas: 1 px, con Mayús 10 px.",
     "Trascina ovunque: si muove l'angolo più vicino. Frecce: 1 px, con Maiusc 10 px.",
     "Faites glisser n'importe où : le coin le plus proche suit. Flèches : 1 px, avec Maj 10 px."},
    {"POSITION", "POZYCJA", "POSITION", "POSICIÓN", "POSIZIONE", "POSITION"},
    {"REMAINING", "POZOSTAŁO", "VERBLEIBEND", "RESTANTE", "RIMANENTE", "RESTANT"},
    {"NOW PLAYING", "TERAZ GRA", "LÄUFT", "REPRODUCIENDO", "IN RIPRODUZIONE", "EN COURS"},
    {"OUTPUT SCREEN", "EKRAN WYJŚCIOWY", "AUSGABEBILDSCHIRM", "PANTALLA DE SALIDA", "SCHERMO DI USCITA", "ÉCRAN DE SORTIE"},
    {"landscape", "poziomy", "quer", "horizontal", "orizzontale", "paysage"},
    {"portrait", "pionowy", "hochkant", "vertical", "verticale", "portrait"},
    {"Second screen detected", "Wykryto drugi ekran", "Zweiter Bildschirm erkannt", "Segunda pantalla detectada",
     "Rilevato un secondo schermo", "Second écran détecté"},
    {"Move the picture there?", "Przenieść tam obraz?", "Bild dorthin verschieben?", "¿Mover la imagen allí?",
     "Spostare lì l'immagine?", "Y déplacer l'image ?"},
    {"Yes", "Tak", "Ja", "Sí", "Sì", "Oui"},
    {"No", "Nie", "Nein", "No", "No", "Non"},
    {"Always", "Zawsze", "Immer", "Siempre", "Sempre", "Toujours"},
};

const QList<Lang::Info> languages{{"en", "English"}, {"pl", "Polski"},   {"de", "Deutsch"},
                                  {"es", "Español"}, {"it", "Italiano"}, {"fr", "Français"}};
int language = 0;
}  // namespace

const QList<Lang::Info>& Lang::available() { return languages; }

void Lang::set(const QString& code) {
    for (int i = 0; i < languages.size(); ++i)
        if (code == QLatin1String(languages[i].code)) language = i;
}

QString Lang::current() { return QLatin1String(languages[language].code); }

QString Lang::tr(const char* english) {
    static const QHash<QString, const Row*> index = [] {
        QHash<QString, const Row*> h;
        for (const Row& r : rows) h.insert(QString::fromUtf8(r.en), &r);
        return h;
    }();
    const QString key = QString::fromUtf8(english);
    const Row* row = index.value(key);
    if (!row) return key;
    const std::array<const char*, 6> texts{row->en, row->pl, row->de, row->es, row->it, row->fr};
    return QString::fromUtf8(texts[language]);
}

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
    {"Reset corners", "Resetuj rogi", "Ecken zurücksetzen", "Restablecer esquinas", "Ripristina angoli", "Réinitialiser les coins"},
    {"Drag anywhere: the nearest corner moves. Arrows: 1 px, with Shift 10 px.",
     "Ciągnij w dowolnym miejscu: rusza się najbliższy róg. Strzałki: 1 px, z Shift 10 px.",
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

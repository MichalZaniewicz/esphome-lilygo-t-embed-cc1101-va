#pragma once
// Every word the device puts on the screen, looked up by its English text.
// To add a language: a code, a name, one more column, and format_date().

#include <cstring>
#include <string>

namespace knob {

enum Lang : uint8_t { EN, PL, DE, NL, FR, ES, LANG_COUNT };
static const char *const LANG_CODES[LANG_COUNT] = {"en", "pl", "de", "nl", "fr", "es"};
static const char *const LANG_NAMES[LANG_COUNT] = {"English", "Polski", "Deutsch", "Nederlands", "Français", "Español"};

static const char *const TEXTS[][LANG_COUNT] = {
    // Categories
    {"Lights", "Światła", "Licht", "Lampen", "Lumières", "Luces"},
    {"Climate", "Ogrzewanie", "Heizung", "Klimaat", "Chauffage", "Clima"},
    {"Music", "Muzyka", "Musik", "Muziek", "Musique", "Música"},
    {"Covers", "Rolety", "Rollläden", "Rolluiken", "Volets", "Persianas"},
    {"Fans", "Nawiew", "Lüftung", "Ventilatie", "Ventilation", "Ventilación"},
    {"Switches", "Przełączniki", "Schalter", "Schakelaars", "Interrupteurs", "Interruptores"},
    {"Scenes", "Sceny", "Szenen", "Scènes", "Scènes", "Escenas"},
    {"Vacuum", "Sprzątanie", "Staubsauger", "Stofzuiger", "Aspirateur", "Aspirador"},
    {"Settings", "Ustawienia", "Einstellungen", "Instellingen", "Paramètres", "Ajustes"},
    {"Sensors", "Czujniki", "Sensoren", "Sensoren", "Capteurs", "Sensores"},
    {"Humidity", "Nawilżanie", "Luftfeuchte", "Vochtigheid", "Humidité", "Humedad"},
    {"Security", "Zabezpieczenia", "Sicherheit", "Beveiliging", "Sécurité", "Seguridad"},
    {"Valves", "Zawory", "Ventile", "Kleppen", "Vannes", "Válvulas"},
    {"Mower", "Kosiarka", "Mähroboter", "Maaier", "Tondeuse", "Cortacésped"},
    // Settings
    {"Volume", "Głośność", "Lautstärke", "Volume", "Volume", "Volumen"},
    {"Brightness", "Jasność", "Helligkeit", "Helderheid", "Luminosité", "Brillo"},
    {"Skin", "Skórka", "Design", "Thema", "Thème", "Tema"},
    {"Language", "Język", "Sprache", "Taal", "Langue", "Idioma"},
    {"Screen off", "Wygaszanie", "Bildschirm aus", "Scherm uit na", "Mise en veille", "Apagar pantalla"},
    {"Automatic", "Automatycznie", "Automatisch", "Automatisch", "Automatique", "Automático"},
    {"Light ring", "Pierścień LED", "LED-Ring", "Ledring", "Anneau LED", "Anillo LED"},
    {"Wake word", "Słowo budzące", "Weckwort", "Wekwoord", "Mot d'éveil", "Palabra clave"},
    {"Knob side", "Strona pokrętła", "Knopfseite", "Knopzijde", "Côté du bouton", "Lado del mando"},
    {"Right", "Z prawej", "Rechts", "Rechts", "À droite", "Derecha"},
    {"Left", "Z lewej", "Links", "Links", "À gauche", "Izquierda"},
    {"Knob direction", "Kierunek obrotu", "Drehrichtung", "Draairichting", "Sens du bouton", "Sentido de giro"},
    {"Normal", "Normalny", "Normal", "Normaal", "Normal", "Normal"},
    {"Reversed", "Odwrócony", "Umgekehrt", "Omgekeerd", "Inversé", "Invertido"},
    {"About", "Informacje", "Info", "Info", "Infos", "Información"},
    {"Battery", "Bateria", "Akku", "Batterij", "Batterie", "Batería"},
    {"IP address", "Adres IP", "IP-Adresse", "IP-adres", "Adresse IP", "Dirección IP"},
    {"Version", "Wersja", "Version", "Versie", "Version", "Versión"},
    {"On", "Włączone", "An", "Aan", "Activé", "Activado"},
    {"Dial", "Tarcza", "Skala", "Wijzerplaat", "Cadran", "Esfera"},
    {"Vinyl", "Winyl", "Vinyl", "Vinyl", "Vinyle", "Vinilo"},
    {"Cosmos", "Kosmos", "Kosmos", "Kosmos", "Cosmos", "Cosmos"},
    {"Board", "Tablica", "Tafel", "Bord", "Tableau", "Panel"},
    {"Flood", "Zalew", "Flut", "Vloed", "Marée", "Marea"},
    {"Lens", "Obiektyw", "Objektiv", "Lens", "Objectif", "Objetivo"},
    // Infrared remotes
    {"Remotes", "Piloty", "Fernbedienungen", "Afstandsbediening", "Télécommandes", "Mandos"},
    {"Add a device", "Dodaj urządzenie", "Neues Gerät", "Apparaat erbij", "Ajouter", "Añadir aparato"},
    {"From your remote", "Z Twojego pilota", "Vom Original", "Van je oude", "Copie la vôtre", "Copia el tuyo"},
    {"Devices: ", "Urządzenia: ", "Geräte: ", "Apparaten: ", "Appareils : ", "Aparatos: "},
    {"Buttons: ", "Klawisze: ", "Tasten: ", "Toetsen: ", "Touches : ", "Botones: "},
    {"Button ", "Klawisz ", "Taste ", "Toets ", "Touche ", "Botón "},
    {"TV", "Telewizor", "Fernseher", "Tv", "Télé", "Televisor"},
    {"Air conditioner", "Klimatyzacja", "Klimaanlage", "Airco", "Climatiseur", "Aire acond."},
    {"Fan", "Wentylator", "Ventilator", "Ventilator", "Ventilateur", "Ventilador"},
    {"Soundbar", "Soundbar", "Soundbar", "Soundbar", "Barre de son", "Barra de sonido"},
    {"Set-top box", "Dekoder", "Receiver", "Decoder", "Décodeur", "Decodificador"},
    {"Projector", "Projektor", "Beamer", "Beamer", "Projecteur", "Proyector"},
    {"Light", "Światło", "Leuchte", "Lamp", "Lampe", "Lámpara"},
    {"Other", "Inne", "Sonstiges", "Overig", "Autre", "Otro"},
    {"Power", "Zasilanie", "Ein, aus", "Aan, uit", "Marche, arrêt", "Encendido"},
    {"Volume up", "Głośniej", "Lauter", "Harder", "Volume plus", "Subir volumen"},
    {"Volume down", "Ciszej", "Leiser", "Zachter", "Volume moins", "Bajar volumen"},
    {"Mute", "Wycisz", "Stumm", "Dempen", "Muet", "Silencio"},
    {"Channel", "Kanał", "Kanal", "Kanaal", "Chaîne", "Canal"},
    {"Channel up", "Kanał w górę", "Kanal vor", "Kanaal omhoog", "Chaîne plus", "Canal siguiente"},
    {"Channel down", "Kanał w dół", "Kanal zurück", "Kanaal omlaag", "Chaîne moins", "Canal anterior"},
    {"Source", "Źródło", "Quelle", "Bron", "Source", "Fuente"},
    {"Up", "Strzałka w górę", "Pfeil hoch", "Pijl omhoog", "Flèche haut", "Flecha arriba"},
    {"Down", "Strzałka w dół", "Pfeil runter", "Pijl omlaag", "Flèche bas", "Flecha abajo"},
    {"Arrow left", "Strzałka w lewo", "Pfeil links", "Pijl links", "Flèche gauche", "Flecha izquierda"},
    {"Arrow right", "Strzałka w prawo", "Pfeil rechts", "Pijl rechts", "Flèche droite", "Flecha derecha"},
    {"Arrows", "Strzałki", "Pfeile", "Pijlen", "Flèches", "Flechas"},
    {"Back", "Wstecz", "Zurück", "Terug", "Retour", "Atrás"},
    {"Menu", "Menu", "Menü", "Menu", "Menu", "Menú"},
    {"Home", "Ekran główny", "Startseite", "Startscherm", "Accueil", "Inicio"},
    {"Play, pause", "Start, pauza", "Start, Pause", "Start, pauze", "Lecture, pause", "Play, pausa"},
    {"Speed", "Prędkość", "Tempo", "Snelheid", "Vitesse", "Velocidad"},
    {"Faster", "Szybciej", "Schneller", "Sneller", "Plus vite", "Más rápido"},
    {"Slower", "Wolniej", "Langsamer", "Langzamer", "Moins vite", "Más lento"},
    {"Swing", "Obrót", "Schwenken", "Zwenken", "Oscillation", "Oscilación"},
    {"Mode", "Tryb", "Modus", "Modus", "Mode", "Modo"},
    {"Brighter", "Jaśniej", "Heller", "Helderder", "Plus clair", "Más brillo"},
    {"Dimmer", "Ciemniej", "Dunkler", "Donkerder", "Moins clair", "Menos brillo"},
    {"Warmth", "Barwa światła", "Lichtfarbe", "Lichtkleur", "Teinte", "Tono de luz"},
    {"Warmer", "Cieplejsze", "Wärmer", "Warmer", "Plus chaud", "Más cálido"},
    {"Cooler", "Zimniejsze", "Kälter", "Koeler", "Plus froid", "Más frío"},
    {"Switch off", "Wyłącz", "Ausschalten", "Uitschakelen", "Éteindre", "Apagar"},
    {"Cooling", "Chłodzenie", "Kühlen", "Koelen", "Froid", "Frío"},
    {"Heating", "Grzanie", "Heizen", "Verwarmen", "Chaud", "Calor"},
    {"Auto", "Auto", "Auto", "Auto", "Auto", "Auto"},
    {"Drying", "Osuszanie", "Entfeuchten", "Drogen", "Séchage", "Secado"},
    {"Fan only", "Sam nawiew", "Nur Lüften", "Ventileren", "Ventilation seule", "Solo ventilar"},
    {"Edit", "Edytuj", "Bearbeiten", "Bewerken", "Modifier", "Editar"},
    {"Delete", "Usuń", "Löschen", "Verwijderen", "Supprimer", "Eliminar"},
    {"Deleted", "Usunięto", "Gelöscht", "Verwijderd", "Supprimé", "Eliminado"},
    {"Sent", "Wysłano", "Gesendet", "Verzonden", "Envoyé", "Enviado"},
    {"No more room", "Brak miejsca", "Kein Platz mehr", "Geen ruimte meer", "Plus de place", "Sin espacio"},
    {"Learned", "Nauczone", "Gelernt", "Geleerd", "Appris", "Aprendido"},
    {"Not learned", "Nienauczone", "Nicht gelernt", "Niet geleerd", "Pas appris", "No aprendido"},
    {"With the knob", "Obracaj pokrętłem", "Mit dem Knopf", "Met de knop", "Avec le bouton", "Con el mando"},
    {"Up, down", "Góra, dół", "Hoch, runter", "Op, neer", "Haut, bas", "Arriba, abajo"},
    {"Left, right", "Lewo, prawo", "Links, rechts", "Links, rechts", "Gauche, droite", "Izq., der."},
    {"Press: OK", "Kliknięcie: OK", "Drücken: OK", "Druk: OK", "Appui : OK", "Pulsar: OK"},
    {"Press: mute", "Kliknięcie: wycisz", "Drücken: stumm", "Druk: dempen", "Appui : muet", "Pulsar: silencio"},
    {"Press it on your remote", "Naciśnij na pilocie", "Auf der Fernbedienung", "Druk op de afstandsb.", "Sur la télécommande", "Púlsalo en tu mando"},
    {"Set this on your remote", "Ustaw to na pilocie", "Fernbedienung so stellen", "Stel dit zo in", "Réglez la télécommande", "Ponlo así en tu mando"},
    {"Received, press the knob", "Mam, kliknij gałkę", "Da, Knopf drücken", "Ontvangen, druk knop", "Reçu, appuyez ici", "Recibido, pulsa aquí"},
    {"Not clear, once more", "Niewyraźnie, jeszcze raz", "Unklar, noch einmal", "Onduidelijk, nog eens", "Pas clair, encore", "No claro, otra vez"},
    {"Same as the last one", "Taki sam jak poprzedni", "Gleich wie zuvor", "Zelfde als de vorige", "Identique au précédent", "Igual que el anterior"},
    {"Knob: skip", "Kliknięcie: pomiń", "Knopf: weiter", "Knop: overslaan", "Bouton : passer", "Pulsa para saltar"},
    // States
    {"Unavailable", "Niedostępne", "Nicht verfügbar", "Niet beschikbaar", "Indisponible", "No disponible"},
    {"now ", "teraz ", "jetzt ", "nu ", "actuel ", "ahora "},
    {"Nothing playing", "Nic nie gra", "Keine Wiedergabe", "Er speelt niets", "Aucune lecture", "Nada en reproducción"},
    {"Cleaning", "Sprząta", "Reinigt", "Aan het zuigen", "En nettoyage", "Limpiando"},
    {"Returning to dock", "Wraca do bazy", "Fährt zur Station", "Keert terug naar dock", "Retour à la base", "Volviendo a la base"},
    {"Docked", "W bazie", "In der Station", "In dock", "Sur la base", "En la base"},
    {"open", "otwarte", "offen", "open", "ouvert", "abierto"},
    {"closed", "zamknięte", "geschlossen", "gesloten", "fermé", "cerrado"},
    {"on", "włączone", "an", "aan", "allumé", "encendido"},
    {"Closed", "Zamknięte", "Geschlossen", "Gesloten", "Fermé", "Cerrado"},
    {"off", "wyłączone", "aus", "uit", "éteint", "apagado"},
    {"Off", "Wyłączone", "Aus", "Uit", "Éteint", "Apagado"},
    {"Colour", "Kolor", "Farbe", "Kleur", "Couleur", "Color"},
    {" to choose from", " do wyboru", " zur Auswahl", " om uit te kiezen", " au choix", " para elegir"},
    {" active", " aktywne", " aktiv", " actief", " actifs", " activos"},
    {"Started", "Uruchomiono", "Gestartet", "Gestart", "Lancé", "Iniciado"},
    // Sensors, locks and alarms
    {"humidity ", "wilgotność ", "Feuchte ", "vocht ", "humidité ", "humedad "},
    {"no data", "brak danych", "keine Daten", "geen gegevens", "pas de données", "sin datos"},
    {"all clear", "w porządku", "alles in Ordnung", "alles in orde", "rien à signaler", "todo en orden"},
    {"All clear", "Wszystko w porządku", "Alles in Ordnung", "Alles in orde", "Rien à signaler", "Todo en orden"},
    {"needs attention", "wymaga uwagi", "bitte prüfen", "vraagt aandacht", "à vérifier", "requiere atención"},
    {"Needs attention: ", "Wymaga uwagi: ", "Bitte prüfen: ", "Vraagt aandacht: ", "À vérifier : ", "Requiere atención: "},
    {"water detected", "wykryto wodę", "Wasser erkannt", "water gedetecteerd", "eau détectée", "agua detectada"},
    {"smoke detected", "wykryto dym", "Rauch erkannt", "rook gedetecteerd", "fumée détectée", "humo detectado"},
    {"gas detected", "wykryto gaz", "Gas erkannt", "gas gedetecteerd", "gaz détecté", "gas detectado"},
    {" secured", " zabezpieczone", " gesichert", " beveiligd", " sécurisés", " asegurados"},
    {"Locked", "Zamknięte na klucz", "Verriegelt", "Op slot", "Verrouillé", "Con llave"},
    {"Unlocked", "Otwarte", "Entriegelt", "Van slot", "Déverrouillé", "Sin llave"},
    {"Locking", "Zamykam", "Verriegelt gerade", "Gaat op slot", "Verrouillage", "Cerrando"},
    {"Unlocking", "Otwieram", "Entriegelt gerade", "Gaat van slot", "Déverrouillage", "Abriendo"},
    {"Jammed", "Zacięte", "Blockiert", "Geblokkeerd", "Bloqué", "Atascado"},
    {"Open", "Otwarte", "Offen", "Open", "Ouvert", "Abierto"},
    {"Disarmed", "Rozbrojony", "Unscharf", "Uitgeschakeld", "Désarmé", "Desarmado"},
    {"Armed", "Uzbrojony", "Scharf", "Ingeschakeld", "Armé", "Armado"},
    {"Arming", "Uzbrajam", "Wird scharf", "Wordt ingeschakeld", "Armement", "Armando"},
    {"Disarm now", "Rozbrój teraz", "Jetzt entschärfen", "Schakel nu uit", "Désarmez", "Desarma ahora"},
    {"Alarm!", "Alarm!", "Alarm!", "Alarm!", "Alarme !", "¡Alarma!"},
    {"Hold the knob", "Przytrzymaj", "Gedrückt halten", "Houd ingedrukt", "Maintenez appuyé", "Mantén pulsado"},
    {"Keep holding", "Trzymaj dalej", "Weiter halten", "Blijf vasthouden", "Continuez", "Sigue pulsando"},
    {"Needs a code", "Wymaga kodu", "Code nötig", "Code vereist", "Code requis", "Requiere código"},
    {"Mowing", "Kosi", "Mäht", "Aan het maaien", "En tonte", "Cortando"},
    // Conversation
    {"Listening", "Słucham", "Ich höre", "Ik luister", "J'écoute", "Escucho"},
    {"Thinking", "Myślę", "Ich denke", "Ik denk na", "Je réfléchis", "Pensando"},
    {"Reply", "Odpowiedź", "Antwort", "Antwoord", "Réponse", "Respuesta"},
    {"Something went wrong", "Coś poszło nie tak", "Etwas ist schiefgelaufen", "Er ging iets mis", "Une erreur est survenue", "Algo ha ido mal"},
    // Clock
    {"Connecting to Home Assistant", "Łączę z Home Assistant", "Verbinde mit Home Assistant", "Verbinden met Home Assistant", "Connexion à Home Assistant", "Conectando a Home Assistant"},
    {"Lights on: ", "Światła: ", "Licht: ", "Lampen: ", "Lumières : ", "Luces: "},
    {"inside ", "w domu ", "innen ", "binnen ", "intérieur ", "dentro "},
    {"Timer", "Minutnik", "Timer", "Timer", "Minuteur", "Temporizador"},
    {"Timer done, press the knob", "Minutnik! Kliknij pokrętło", "Timer! Knopf drücken", "Timer klaar, druk op de knop", "Minuteur ! Appuyez", "¡Tiempo! Pulsa el mando"},
    // Update
    {"Installing", "Instaluję", "Installiere", "Installeren", "Installation", "Instalando"},
    {"Restarting", "Uruchamiam ponownie", "Neustart", "Opnieuw starten", "Redémarrage", "Reiniciando"},
    {"Do not unplug me", "Nie odłączaj mnie", "Nicht ausstecken", "Niet loskoppelen", "Ne me débranchez pas", "No me desconectes"},
    // First start
    {"Hello", "Cześć", "Hallo", "Hallo", "Bonjour", "Hola"},
    {"Step 1 of 2", "Krok 1 z 2", "Schritt 1 von 2", "Stap 1 van 2", "Étape 1 sur 2", "Paso 1 de 2"},
    {"Step 2 of 2", "Krok 2 z 2", "Schritt 2 von 2", "Stap 2 van 2", "Étape 2 sur 2", "Paso 2 de 2"},
    {"Use the install page", "Na stronie instalacji", "Auf der Installationsseite", "Via de installatiepagina", "Sur la page d'installation", "En la página de instalación"},
    {"or join the hotspot", "albo przez hotspot", "oder über den Hotspot", "of via de hotspot", "ou via le point d'accès", "o con el punto de acceso"},
    {"Connecting", "Łączę", "Verbinde", "Verbinden", "Connexion", "Conectando"},
    {"Add me in Settings,", "Dodaj mnie: Ustawienia,", "Hinzufügen: Einstellungen,", "Voeg toe: Instellingen,", "Ajout : Paramètres,", "Añádeme: Ajustes,"},
    {"Devices & services", "Urządzenia oraz usługi", "Geräte & Dienste", "Apparaten & diensten", "Appareils et services", "Dispositivos y servicios"},
    // Battery and sleep
    {"Battery low", "Słaba bateria", "Akku schwach", "Batterij bijna leeg", "Batterie faible", "Batería baja"},
    {"Battery empty", "Bateria pusta", "Akku leer", "Batterij leeg", "Batterie vide", "Batería agotada"},
    {"Connect the charger", "Podłącz ładowarkę", "Ladegerät anschließen", "Sluit de oplader aan", "Branchez le chargeur", "Conecta el cargador"},
    {"Going to sleep", "Zasypiam", "Schlafmodus", "Slaapstand", "Mise en veille", "Modo de reposo"},
    {"Press the knob to wake", "Wciśnij pokrętło, by obudzić", "Zum Aufwecken Knopf drücken", "Druk op de knop om te wekken", "Appuyez pour réveiller", "Pulsa el mando para activar"},
    // Weather
    {"clear", "bezchmurnie", "klar", "helder", "ciel clair", "despejado"},
    {"cloudy", "pochmurno", "bewölkt", "bewolkt", "nuageux", "nublado"},
    {"severe weather", "uwaga na pogodę", "Unwetter", "noodweer", "alerte météo", "alerta meteorológica"},
    {"fog", "mgła", "Nebel", "mist", "brouillard", "niebla"},
    {"hail", "grad", "Hagel", "hagel", "grêle", "granizo"},
    {"storm", "burza", "Gewitter", "onweer", "orage", "tormenta"},
    {"partly cloudy", "przejaśnienia", "teils bewölkt", "half bewolkt", "éclaircies", "parcialmente nublado"},
    {"heavy rain", "ulewa", "Starkregen", "stortregen", "forte pluie", "lluvia intensa"},
    {"rain", "deszcz", "Regen", "regen", "pluie", "lluvia"},
    {"snow", "śnieg", "Schnee", "sneeuw", "neige", "nieve"},
    {"sleet", "deszcz ze śniegiem", "Schneeregen", "natte sneeuw", "pluie et neige", "aguanieve"},
    {"sunny", "słonecznie", "sonnig", "zonnig", "ensoleillé", "soleado"},
    {"windy", "wietrznie", "windig", "winderig", "venteux", "ventoso"},
    // Samples for screenshots
    {"What's the weather tomorrow?", "Jaka będzie jutro pogoda?", "Wie wird das Wetter morgen?", "Wat voor weer wordt het?", "Quel temps demain ?", "¿Qué tiempo hará mañana?"},
    {"Tomorrow will be sunny, 21 degrees in the afternoon.", "Jutro będzie słonecznie, po południu 21 stopni.", "Morgen wird es sonnig, nachmittags 21 Grad.", "Morgen wordt het zonnig, 's middags 21 graden.", "Demain, soleil et 21 degrés l'après-midi.", "Mañana hará sol, 21 grados por la tarde."},
};

static const char *const WEEKDAYS[LANG_COUNT][7] = {  // Sunday first
    {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"},
    {"niedziela", "poniedziałek", "wtorek", "środa", "czwartek", "piątek", "sobota"},
    {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"},
    {"zondag", "maandag", "dinsdag", "woensdag", "donderdag", "vrijdag", "zaterdag"},
    {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"},
    {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"}};
static const char *const MONTHS[LANG_COUNT][12] = {
    {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"},
    {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca", "lipca", "sierpnia", "września", "października", "listopada", "grudnia"},
    {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"},
    {"januari", "februari", "maart", "april", "mei", "juni", "juli", "augustus", "september", "oktober", "november", "december"},
    {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"},
    {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre"}};

inline const char *translate(int lang, const char *english) {
  if (lang > 0 && lang < LANG_COUNT) {
    for (const auto &row : TEXTS) {
      if (row[EN] == english || strcmp(row[EN], english) == 0)
        return row[lang];
    }
  }
  return english;
}
inline int lang_index(const std::string &code) {
  for (int i = 0; i < LANG_COUNT; i++) {
    if (code == LANG_CODES[i])
      return i;
  }
  return EN;
}
// weekday 1 = Sunday, month 1 = January, as in ESPTime
inline std::string format_date(int lang, int weekday, int day, int month) {
  const std::string w = WEEKDAYS[lang][weekday - 1], m = MONTHS[lang][month - 1];
  std::string d = std::to_string(day);
  if (lang == FR)
    return w + " " + (day == 1 ? "1er" : d) + " " + m;
  if (lang == NL)
    return w + " " + d + " " + m;
  return w + ", " + d + (lang == DE ? ". " : lang == ES ? " de " : " ") + m;
}

}  // namespace knob

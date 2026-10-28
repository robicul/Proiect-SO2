Proiect-SO2: Pisicile explozive (client-server TCP)

Implementam jocul Exploding Kittens (editia originala) pentru 2 jucatori, cu un server care tine toata logica si clienti cu interfata in ncurses.

ARHITECTURA

Aplicatia are doua componente: un server si un client. Comunica prin TCP.

Server
- Asculta pe un socket si accepta conexiuni de la clienti.
- Fiecare jucator isi spune numele la conectare, iar serverul il identifica dupa el.
- Jucatorii care asteapta stau intr-o coada (lobby). Cand sunt doi, serverul ii pune intr-un meci.
- Fiecare meci ruleaza intr-un thread separat, deci se pot juca mai multe meciuri in acelasi timp.
- Serverul tine starea meciului: pachetul, pila de decartate, mana fiecarui jucator, cine e la rand si cate ture mai are.
- La finalul unui meci, cei doi jucatori pot incepe altul fara sa se reconecteze.
- Serverul face toata logica: valideaza mutarile si aplica efectele cartilor.

Client
- Se conecteaza la server si trimite numele.
- Asteapta pana primeste un adversar de la server.
- Afiseaza tabla in ncurses: cartile din mana, cate carti are adversarul, ultima carte decartata, mesajele din joc si al cui este randul.
- Citeste comenzile jucatorului si le trimite serverului. Nu verifica regulile si nu are logica de joc.

Protocol

Mesaje text, cate unul pe linie. Prima varianta, pe care o putem modifica in timpul implementarii: NAME, START, STATE, YOUR_TURN, PLAY, DRAW, NOPE, RESULT, GAME_OVER, REMATCH.


REGULILE JOCULUI

Scop: castiga ultimul jucator care nu a explodat.

Pregatire
- Se scot din pachet cele 4 Exploding Kitten si cele 6 Defuse.
- Fiecare jucator primeste cate un Defuse.
- La 2-3 jucatori se pun inapoi in pachet doar 2 Defuse, celelalte ies din joc.
- Se amesteca pachetul si fiecare jucator primeste 7 carti (8 in mana, cu Defuse-ul).
- Se adauga in pachet (numar de jucatori - 1) Exploding Kitten, deci 1 pentru un meci de 2 jucatori. Pachetul se amesteca din nou.
- Incepe un jucator ales aleatoriu de server.

Tura unui jucator
1. Poate juca oricate carti vrea, sau niciuna.
2. Isi incheie tura tragand prima carte din pachet.

Exploding Kitten si Defuse
- Daca trage Exploding Kitten si nu are Defuse, explodeaza: pierde si isi decarteaza toata mana.
- Daca are Defuse, il joaca si pune Exploding Kitten inapoi in pachet, in secret, in orice pozitie. Tura se incheie.

Efectul cartilor
- Attack: nu tragi carte, iar urmatorul jucator face 2 ture la rand. Daca si el joaca Attack, urmatorul face toate turele ramase plus 2.
- Skip: incheii tura fara sa tragi. Impotriva unui Attack anuleaza o tura din cele 2.
- Favor: adversarul iti da o carte la alegerea lui.
- Shuffle: amesteci pachetul.
- See the Future: te uiti in secret la primele 3 carti si le lasi in aceeasi ordine.
- Nope: anuleaza orice carte in afara de Exploding Kitten si Defuse. Se poate juca oricand, chiar si in tura altuia, si poate fi anulat cu alt Nope.
- Cat cards: nu se joaca singure, doar in combinatii.

Combinatii speciale
- Doua carti cu acelasi titlu: furi o carte la intamplare din mana adversarului.
- Trei carti cu acelasi titlu: numesti o carte, iar adversarul ti-o da daca o are.
- Cinci carti cu titluri diferite: iei orice carte din pila de decartate (optional, daca avem timp).


LISTA DE CARTI (56 in total)

- Exploding Kitten - 4
- Defuse - 6 (Anuleaza explozia. Jucatorul pune Exploding Kitten inapoi in pachet, in secret, oriunde vrea)
- Attack (2 ture) - 4 (Nu tragi carte, iar adversarul face 2 ture la rand)
- Skip - 4 (Inchei tura fara sa tragi)
- Favor - 4 (Adversarul iti da o carte la alegerea lui)
- Shuffle - 4 (Amesteca pachetul)
- See the Future (primele 3 carti) - 5 (Te uiti la primele 3 carti din pachet, fara sa le schimbi)
- Nope - 5 (Anuleaza orice carte, in afara de Exploding Kitten si Defuse. Se poate juca oricand si poate fi anulat cu alt Nope)
- Cat cards: Tacocat, Cattermelon, Potato, Beard, Rainbow (4 din fiecare) - 20 (Doar in combinatii: doua cu acelasi titlu fura o carte la intamplare, trei cu acelasi titlu fura o carte numita)


IMPARTIREA

- Server: logica de joc | pachetul si amestecarea, mainile jucatorilor, efectul fiecarei carti, Nope, Defuse, tura si Attack, conditia de castig (Robert)
- Server: retea si concurenta | socket, accept, lobby, perechi de jucatori, mai multe meciuri in paralel, nume jucatori, meci nou cu aceiasi jucatori, deconectari (Madalin)
- Client + GUI ncurses | conectarea la server, partea de client din protocol, afisarea tablei, citirea comenzilor, mesaje si starea de asteptare (Theodor)

Impreuna facem protocolul de mesaje, testarea cap-coada si documentatia.

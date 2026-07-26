# Plan d'Architecture et de Répartition ft_irc (42/1337)

Ce document décrit la stratégie de travail en parallèle pour une équipe de 3 personnes sur le projet `ft_irc` (C++98).

## Objectif Global
Créer un serveur IRC non-bloquant gérant plusieurs clients via le multiplexing d'E/S (typiquement `poll()`), sans utiliser de multithreading, en respectant les normes strictes de C++98 et les RFC 1459/2812.

## Flux Intégré Actuel

```text
NetworkServer -> IrcProtocol -> IrcBufferManager -> IrcParser
              -> IrcCommandDispatcher -> CommandExecutor -> commande IRC
              -> ClientOutput -> file de sortie de NetworkServer
```

- [Guide pas à pas du parseur](docs/PARSER_GUIDE_STEP_BY_STEP.md)
- [Guide de compatibilité du moteur réseau](docs/NETWORK_ENGINE_COMPATIBILITY.md)
- [Flowchart Mermaid complet](docs/FT_IRC_COMPLETE_FLOWCHART.mmd)
- [Contrat d'intégration du parseur](PARSER_INTEGRATION.md)

## Compilation et Tests

```sh
make
make test
./ircserv <port> <mot_de_passe>
```

## Répartition des Tâches (3 Personnes en Parallèle)

### 👤 Personne 1 : Le Moteur Réseau (Network Engine & Core Server)
Responsable des communications de bas niveau, des sockets et du multiplexing.
*   **Tâches :**
    *   Création de la classe principale `Server`.
    *   Initialisation : `socket()`, `setsockopt()`, `fcntl(fd, F_SETFL, O_NONBLOCK)`, `bind()` et `listen()`.
    *   Gestion de la boucle principale avec `poll()` (ou `select()`, `epoll()`, `kqueue()`).
    *   Acceptation des nouvelles connexions avec `accept()`.
    *   Réception (`recv()`) des données brutes des clients.
    *   Envoi (`send()`) des données formatées vers les clients.
    *   Gestion propre des déconnexions (fermeture de socket, nettoyage de `pollfd`).
*   **Test indépendant :** Créer un programme serveur qui accepte plusieurs connexions avec `netcat` ou `hexchat` et affiche tout ce qui est reçu (Echo Server).

### 👤 Personne 2 : Le Parseur & Buffer Manager (Protocol & Dispatcher)
Responsable de l'assemblage des données TCP fragmentées et de l'interprétation du protocole IRC.
*   **Tâches :**
    *   **Buffer Management :** Stocker les données reçues de la Personne 1. Le TCP peut fragmenter les messages. Il faut accumuler dans un buffer (`std::string`) jusqu'à trouver la séquence de fin `\r\n` (CRLF).
    *   **Parsing :** Une fois une ligne complète isolée, l'analyser (ex: `PRIVMSG #1337 :salam`) pour extraire : le préfixe (optionnel), la commande, et les paramètres.
    *   **Dispatcher :** Implémenter un système (ex: `std::map<std::string, void (Server::*)(Client&, std::vector<std::string>)>`) pour lier une chaîne de commande (ex: "JOIN") à sa fonction d'exécution.
*   **Test indépendant :** Créer un `main()` qui prend des chaînes de caractères complexes, parfois coupées en deux, et vérifie que le parseur les assemble correctement et extrait bien les bons arguments.

### 👤 Personne 3 : La Logique Métier (State, Channels, Users & Commands)
Responsable des règles de l'IRC, des canaux, et de l'exécution des commandes.
*   **Tâches :**
    *   Création de la classe `Client` (ou `User`) : Stocker le FD, le nickname, le username, l'état d'authentification et les canaux rejoints.
    *   Création de la classe `Channel` : Stocker le nom, le topic, les clients membres, les opérateurs, les modes (`+i`, `+t`, `+k`, `+o`, `+l`).
    *   Implémentation logique des commandes exigées par le sujet :
        *   Connexion : `PASS`, `NICK`, `USER`
        *   Canaux : `JOIN`, `PART`, `TOPIC`, `NAMES`
        *   Messages : `PRIVMSG`
        *   Opérateurs : `KICK`, `INVITE`, `MODE`
    *   Gestion et formatage des réponses numériques IRC (Numeric Replies, ex: `403 ERR_NOSUCHCHANNEL`, `001 RPL_WELCOME`).
*   **Test indépendant :** Créer un environnement mocké avec des clients et canaux fictifs en mémoire, et exécuter les fonctions métier pour vérifier que l'état change correctement (ex: un utilisateur ne peut pas `KICK` s'il n'est pas opérateur).

## Ordre d'Intégration
1.  **Phase 1 (Développement Isolé) :** Chacun travaille sur sa partie avec des `main()` de test séparés.
2.  **Phase 2 (Intégration Réseau + Parseur) :** Le serveur réseau de P1 envoie ses données reçues au parseur de P2.
3.  **Phase 3 (Intégration Complète) :** Le parseur de P2 appelle les commandes métier de P3. P3 utilise l'interface d'envoi de P1 pour répondre aux clients.

## Bonus (À faire à la fin)
*   **Bot IRC :** Un processus séparé (ou intégré) qui se connecte comme un client normal et offre un service (jeu, stats, etc.).
*   **Transfert de Fichiers (DCC) :** Implémentation du protocole d'envoi de fichiers direct entre clients.

# Monitor de radiação com contador Geiger

Sistema de monitorização de radiação desenvolvido como trabalho de licenciatura em Engenharia Electrónica (Universidade Eduardo Mondlane, 2025).

## Componentes

- **Firmware (`main.cpp`)**: ESP32 que lê o contador Geiger, calcula a dose e envia os dados por HTTP POST.
- **Backend (`dados.php`)**: recebe os dados, classifica o nível de radiação, obtém a morada por geocodificação reversa (Nominatim) e guarda em MySQL.
- **Base de dados (`ediosc_radiation-monitor.sql`)**: esquema das tabelas `current_data` e `historical_data`.
- **Frontend (`index.html`)**: painel com mapa Leaflet e histórico de medições.

## Classificação do nível

| Dose (µSv/h) | Nível    |
|--------------|----------|
| até 0,5      | Normal   |
| até 1,0      | Elevado  |
| acima de 1,0 | Perigo   |

## Como instalar

1. **Base de dados.** Cria uma base de dados MySQL e importa `ediosc_radiation-monitor.sql`.
2. **Password.** No servidor, define a variável de ambiente `DB_PASSWORD` com a password da base de dados. Se o servidor não suportar variáveis de ambiente, substitui `SUA_PASSWORD_AQUI` em `dados.php` apenas na cópia do servidor. Nunca envies essa cópia para o GitHub.
3. **Servidor.** Envia `dados.php` e `index.html` para a pasta pública do servidor.
4. **Firmware.** Em `main.cpp`, preenche `ssid` e `password` com a rede WiFi e carrega o programa no ESP32 pelo Arduino IDE. Não publiques estes valores.

## Notas de segurança

- A password da base de dados não está no código. 
- Os registos reais de medição (com moradas e coordenadas) não estão incluídos no repositório.
- O `dados.php` aceita pedidos de qualquer origem (`Access-Control-Allow-Origin: *`), o que é adequado para um protótipo, mas deve ser restringido num sistema em produção.

## Limitações

- A geocodificação reversa respeita o limite de 1 pedido por segundo do Nominatim, com uma pausa de 1 segundo por pedido.
- Os limites de classificação são os definidos no projecto e não são normas oficiais de proteção radiológica.

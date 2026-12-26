<?php
date_default_timezone_set('Africa/Maputo');
header("Access-Control-Allow-Origin: *");
header("Content-Type: application/json; charset=UTF-8");


/// Função para geocodificação reversa
function getReverseGeocoding($lat, $lon) {
    // Se as coordenadas são 0, retorna desconhecido
    if ($lat == 0.0 && $lon == 0.0) {
        return "Localização desconhecida";
    }
    
    $url = "https://nominatim.openstreetmap.org/reverse?format=json&lat=$lat&lon=$lon&zoom=16&addressdetails=1";
    
    $options = [
        'http' => [
            'header' => "User-Agent: RadiationMonitorApp/1.0 (edilson.oscar6@gmail.com)\r\n",
            'timeout' => 15,
            'method' => 'GET'
        ]
    ];
    
    $context = stream_context_create($options);
    
    // Adiciona delay para respeitar a política do Nominatim (1 request por segundo)
    sleep(1);
    
    try {
        $response = file_get_contents($url, false, $context);
        
        if ($response === FALSE) {
            $error = error_get_last();
            error_log("Erro ao acessar Nominatim: " . $error['message']);
            return "Localização desconhecida";
        }
        
        $data = json_decode($response, true);
        
        if (isset($data['error'])) {
            error_log("Nominatim error: " . $data['error']);
            return "Localização desconhecida";
        }
        
        if (!isset($data['address'])) {
            error_log("Endereço não encontrado para coordenadas: $lat, $lon");
            return "Localização desconhecida";
        }
        
        $address = $data['address'];
        
        // Debug: log dos dados recebidos
        error_log("Dados do endereço recebidos: " . json_encode($address));
        
        // Construir endereço no formato desejado
        $addressParts = [];
        
        // Road/Street
        if (isset($address['road'])) {
            $addressParts[] = $address['road'];
        } elseif (isset($address['street'])) {
            $addressParts[] = $address['street'];
        }
        
        // Suburb/Neighbourhood
        if (isset($address['suburb'])) {
            $addressParts[] = $address['suburb'];
        } elseif (isset($address['neighbourhood'])) {
            $addressParts[] = $address['neighbourhood'];
        }
        
        // City/Town/Village
        $city = '';
        if (isset($address['city'])) {
            $city = $address['city'];
        } elseif (isset($address['town'])) {
            $city = $address['town'];
        } elseif (isset($address['village'])) {
            $city = $address['village'];
        }
        
        // Para Maputo, formatação específica
        if ($city && stripos($city, 'maputo') !== false) {
            $addressParts[] = 'Cidade de Maputo';
        } elseif ($city) {
            $addressParts[] = $city;
        }
        
        // Country - sempre Moçambique para suas coordenadas
        if (isset($address['country'])) {
            if (stripos($address['country'], 'mozambique') !== false || 
                stripos($address['country'], 'moçambique') !== false) {
                $addressParts[] = 'Moçambique';
            } else {
                $addressParts[] = $address['country'];
            }
        } else {
            // Assume Moçambique pelas coordenadas
            $addressParts[] = 'Moçambique';
        }
        
        // Remove elementos vazios
        $formattedAddress = implode(', ', array_filter($addressParts));
        
        // Se ainda estiver vazio, tenta usar display_name
        if (empty($formattedAddress) && isset($data['display_name'])) {
            $formattedAddress = $data['display_name'];
            // Encurta se for muito longo
            if (strlen($formattedAddress) > 100) {
                $formattedAddress = substr($formattedAddress, 0, 100) . '...';
            }
        }
        
        return $formattedAddress ?: "Localização desconhecida";
        
    } catch (Exception $e) {
        error_log("Exceção na geocodificação: " . $e->getMessage());
        return "Localização desconhecida";
    }
}

// Conexão com o banco de dados
$servername = "localhost";
$username = "ediosc_radiation-monitor";
// Password fora do código: lida de variável de ambiente DB_PASSWORD.
// Se o servidor não suportar variáveis de ambiente, substitua SUA_PASSWORD_AQUI
// apenas na cópia do servidor. Nunca envie essa cópia para o GitHub.
$password = getenv('DB_PASSWORD') ?: 'SUA_PASSWORD_AQUI';
$dbname = "ediosc_radiation-monitor";

if ($password === 'SUA_PASSWORD_AQUI') {
    die(json_encode(["status" => "error", "message" => "Password da base de dados não configurada"]));
}
$conn = new mysqli($servername, $username, $password, $dbname);

if ($conn->connect_error) {
    die(json_encode(["status" => "error", "message" => "Connection failed: " . $conn->connect_error]));
}

if ($_SERVER['REQUEST_METHOD'] === 'POST') {
    $input = file_get_contents('php://input');
    parse_str($input, $_POST);
    
    if (!isset($_POST['datetime']) || !isset($_POST['cpm']) || !isset($_POST['usv'])) {
        echo json_encode(["status" => "error", "message" => "Missing required fields"]);
        exit;
    }
    
    $datetime = $conn->real_escape_string($_POST['datetime']);
    $latitude = isset($_POST['latitude']) ? floatval($_POST['latitude']) : 0.0;
    $longitude = isset($_POST['longitude']) ? floatval($_POST['longitude']) : 0.0;
    $cpm = intval($_POST['cpm']);
    $usv = floatval($_POST['usv']);
    
    // DETERMINAR NÍVEL DE RADIAÇÃO COM OS NOVOS VALORES
    if ($usv <= 0.5) {
        $level = "Normal";
    } elseif ($usv <= 1.0) {
        $level = "Elevado";
    } else {
        $level = "Perigo";
    }
    
    $level = $conn->real_escape_string($level);
    $address = getReverseGeocoding($latitude, $longitude);
    
    // Atualiza dados atuais
    $conn->query("DELETE FROM current_data");
    
    $stmt = $conn->prepare("INSERT INTO current_data 
        (id, datetime, latitude, longitude, cpm, usv, radiation_level, address) 
        VALUES (1, ?, ?, ?, ?, ?, ?, ?)");
    $stmt->bind_param("sddidss", $datetime, $latitude, $longitude, $cpm, $usv, $level, $address);
    
    if (!$stmt->execute()) {
        echo json_encode(["status" => "error", "message" => "Error saving current data: " . $stmt->error]);
        $stmt->close();
        exit;
    }
    $stmt->close();
    
    // Insere dados históricos
    $stmt2 = $conn->prepare("INSERT INTO historical_data 
        (datetime, latitude, longitude, cpm, usv, radiation_level, address) 
        VALUES (?, ?, ?, ?, ?, ?, ?)");
    $stmt2->bind_param("sddidss", $datetime, $latitude, $longitude, $cpm, $usv, $level, $address);
    
    if (!$stmt2->execute()) {
        echo json_encode(["status" => "error", "message" => "Error saving historical data: " . $stmt2->error]);
        $stmt2->close();
        exit;
    }
    $stmt2->close();
    
    echo json_encode(["status" => "success", "message" => "Data saved successfully"]);
    
} elseif ($_SERVER['REQUEST_METHOD'] === 'GET') {
    if (isset($_GET['type'])) {
        if ($_GET['type'] == 'current') {
            $result = $conn->query("SELECT datetime, latitude, longitude, cpm, usv, radiation_level, address FROM current_data LIMIT 1");
            if ($result->num_rows > 0) {
                $data = $result->fetch_assoc();
                echo json_encode($data);
            } else {
                echo json_encode(["status" => "error", "message" => "No current data available"]);
            }
        } elseif ($_GET['type'] == 'historical') {
            $query = "SELECT datetime, latitude, longitude, cpm, usv, radiation_level, address FROM historical_data";
            
            if (isset($_GET['start']) && isset($_GET['end'])) {
                $start = $conn->real_escape_string($_GET['start']);
                $end = $conn->real_escape_string($_GET['end']);
                $query .= " WHERE datetime BETWEEN '$start 00:00:00' AND '$end 23:59:59'";
            }
            
            $query .= " ORDER BY datetime DESC";
            $result = $conn->query($query);
            
            $data = array();
            while ($row = $result->fetch_assoc()) {
                $data[] = $row;
            }
            echo json_encode($data);
        }
    } else {
        echo json_encode(["status" => "error", "message" => "Invalid request type"]);
    }
} else {
    echo json_encode(["status" => "error", "message" => "Invalid request method"]);
}

$conn->close();
?>
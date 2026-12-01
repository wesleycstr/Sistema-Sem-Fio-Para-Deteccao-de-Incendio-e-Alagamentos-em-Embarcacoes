<?php
ini_set('display_errors', 1);
error_reporting(E_ALL);

include 'conexao.php';

include 'logs.php';

include 'processar_alertas.php';

header('Content-Type: text/event-stream');
header('Cache-Control: no-cache');
header('Connection: keep-alive');

function horaLocal($dataUTC) {
    if (empty($dataUTC)) {
        return '';
    }

    $data = new DateTime($dataUTC, new DateTimeZone('UTC'));
    $data->setTimezone(new DateTimeZone('America/Sao_Paulo'));

    return $data->format('d/m/Y H:i:s');
}

while (ob_get_level() > 0) {
    ob_end_flush();
}

ob_implicit_flush(true);

while(true){

processarAlertas($conn);


$sql = "

SELECT 
    sensores.id,
    sensores.device_token,
    sensores.localizacao,
    sensores.estado AS status,
    sensores.alarme_sonoro,
    dados.temperatura,
    dados.umidade,
    dados.gas_co,
    dados.data_hora

FROM sensores

LEFT JOIN dados
ON dados.id = (

    SELECT id
    FROM dados d2
    WHERE d2.id_sensor = sensores.id
    ORDER BY data_hora DESC
    LIMIT 1

)

ORDER BY sensores.ordem

";

$result = $conn->query($sql);

$html = "";
$cards = "";

$erroSensores = false;
$erroEventos = false;
$alarmeSonoroAmbiental = false;

while($row = $result->fetch_assoc()){

    // Alarme ambiental sonoro: estado 3 (ALARME) e som habilitado.
    if(
        intval($row['status']) === 3 &&
        intval($row['alarme_sonoro']) === 1
    ){
        $alarmeSonoroAmbiental = true;
    }

    $classe = "";
    $cor = "#161616";
    $statusTexto = "DESCONHECIDO";

    $temperatura = isset($row['temperatura'])
    ? number_format($row['temperatura'], 2, '.', '')
    : '--';

    $umidade = isset($row['umidade'])
    ? number_format($row['umidade'], 2, '.', '')
    : '--';

    $gas = isset($row['gas_co'])
    ? number_format($row['gas_co'], 2, '.', '')
    : '--';

    if(empty($row['data_hora'])){

    $offline = true;

    }else{

        $ultimaAtualizacao = strtotime($row['data_hora']);

        $offline = (time() - $ultimaAtualizacao) > 10; //Ajuste para que o sensor seja considerado off line
    }

    /* estado atual salvo no banco */

    $sqlOffline = "

    SELECT offline

    FROM sensores

    WHERE id='{$row['id']}'

    ";

    $resultOffline = $conn->query($sqlOffline);

    $rowOffline = $resultOffline->fetch_assoc();

    $offlineAnterior = $rowOffline['offline'];

    if($offline){

        if($offlineAnterior == 0){

            registrarLog(
                $conn,
                $row['id'],
                "Sensor ficou OFFLINE",
                "Nenhuma comunicação recebida há mais de 10 segundos"
            );

            $conn->query("

                UPDATE sensores

                SET offline = 1

                WHERE id='{$row['id']}'

            ");

        }

        $cor = "#424242";
        $statusTexto = "OFFLINE";
        $classe = "";

        // SOMENTE A ABA DE SENSORES
        $erroSensores = true;

    }

    else{
        if($offlineAnterior == 1){

            registrarLog(
                $conn,
                $row['id'],
                "Sensor voltou ONLINE",
                "Comunicação com o sensor restabelecida"
            );

            $conn->query("

            UPDATE sensores

            SET offline = 0

            WHERE id='{$row['id']}'

            ");

        }

        switch($row['status']){

            case 1:
                $cor = "#2e7d32";
                $statusTexto = "NORMAL";
                break;

            case 2:
                $cor = "#f9a825";
                $statusTexto = "ATENÇÃO";
                break;

            case 3:
                $classe = "alarme";
                $statusTexto = "ALARME";
                break;
        }


    }

           /* ===========================
   COR DOS CARDS
=========================== */

$classeCard = "normal";

if($offline){

    $classeCard = "offline";

}else{

    switch($row['status']){

        case 1:
            $classeCard = "normal";
            break;

        case 2:
            $classeCard = "atencao";
            break;

        case 3:
            $classeCard = "alarme";
            break;

    }

}

/* ===========================
   CARD DO SENSOR
=========================== */

$cards .= "
<div class='cardSensor $classeCard'
onclick='abrirModal({$row['id']})'>


<div class='cardTitulo'>

{$row['localizacao']}

</div>

<div class='cardValor'>
🌡 {$temperatura} °C
</div>

<div class='cardValor'>
💧 {$umidade} %
</div>

<div class='cardValor'>
☁ {$gas} ppm
</div>

<div class='cardValor'>
🕒 " . horaLocal($row['data_hora']) . "
</div>

<div class='cardStatus'>
{$statusTexto}
</div>

</div>

";


    $html .= "

<tr
    data-id='{$row['id']}'
    class='$classe'
    style='background-color:$cor'>

        <td class='dragHandle'
        style='
        width:35px;
        text-align:center;
        cursor:grab;
        font-size:20px;
        '>

        ☰

        </td>

        <td>{$row['device_token']}</td>

        <td>{$row['localizacao']}</td>

        <td>{$temperatura} °C</td>

        <td>{$umidade} %</td>

        <td>{$gas}</td>

        <td>{$statusTexto}</td>

        <td>" . horaLocal($row['data_hora']) . "</td>

        <td>

        <button class='btnConfig'
        onclick='abrirModal({$row['id']})'>

        ⚙️

        </button>

        </td>

        <td>

        <button
        class='btnExcluir'
        onclick='excluirSensor({$row['id']})'>

        🗑️

        </button>

        </td>

    </tr>

    ";
}

/* =====================================================
   CONSULTA RELACIONADA À TABELA DE EVENTOS
===================================================== */

$htmlEventos = "";
$cardsEventos = "";

$alarmeSonoroEvento = false;

$sql = "

SELECT

    id,
    device_token,
    canal,
    localizacao,
    nome_evento,
    nivel_evento,
    estado,
    estado_anterior,
    data_hora,
    alarme_sonoro,
    offline

FROM sensores_evento

ORDER BY ordem_eventos

";

$resultEventos = $conn->query($sql);


/* =====================================================
   VERIFICA SE A CONSULTA FUNCIONOU
===================================================== */

if(!$resultEventos){

    error_log(
        "Erro SQL sensores_evento: " .
        $conn->error
    );

}else{

    while($row = $resultEventos->fetch_assoc()){


        /* =============================================
           ALARME SONORO
        ============================================= */

        if(
            intval($row['estado']) === 1 &&
            intval($row['alarme_sonoro']) === 1
        ){

            $alarmeSonoroEvento = true;

        }


        /* =============================================
           VERIFICA OFFLINE
        ============================================= */

        if(empty($row['data_hora'])){

            $offline = true;

        }else{

            $ultimaAtualizacao =
                strtotime($row['data_hora']);

            $diferenca =
                time() - $ultimaAtualizacao;

            $offline =
                $diferenca > 60; //Ajuste para que o sensor seja considerado offline

        }


        /* =============================================
           ATUALIZA OFFLINE NO BANCO
        ============================================= */

        if($offline){

            //$erroGeral = true;
            $erroEventos = true;
            $conn->query("

                UPDATE sensores_evento

                SET offline = 1

                WHERE id='{$row['id']}'

            ");

        }else{

            $conn->query("

                UPDATE sensores_evento

                SET offline = 0

                WHERE id='{$row['id']}'

            ");

        }


        /* =============================================
           STATUS
        ============================================= */

        $status = $offline
            ? "OFFLINE"
            : "ONLINE";


        /* =============================================
           COR DA LINHA
        ============================================= */

        $cor = "#2e7d32";


        if($offline){

            $cor = "#616161";

        }else{

            if(intval($row['estado']) === 1){

                switch($row['nivel_evento']){

                    case "Informação":

                        $cor = "#1565c0";

                        break;

                    case "Atenção":

                        $cor = "#f9a825";

                        break;

                    case "Crítico":

                        $cor = "#c62828";

                        break;

                    default:

                        $cor = "#2e7d32";

                        break;
                }

            }

        }


        /* =============================================
           ÍCONE
        ============================================= */

        switch($row['nivel_evento']){

            case "Informação":

                $icone = "ℹ";

                break;

            case "Atenção":

                $icone = "⚠";

                break;

            case "Crítico":

                $icone = "🚨";

                break;

            default:

                $icone = "ℹ";

                break;

        }


        /* =============================================
           CARD PARA O GRID DE EVENTOS
        ============================================= */

        if($offline){
            $classeCardEvento = "offline";
            $textoEstadoEvento = "OFFLINE";
        }elseif(intval($row['estado']) === 1){
            $textoEstadoEvento = "ATIVADO";
            if($row['nivel_evento'] === "Crítico"){
                $classeCardEvento = "alarme";
            }elseif($row['nivel_evento'] === "Atenção"){
                $classeCardEvento = "atencao";
            }elseif($row['nivel_evento'] === "Informação"){
                $classeCardEvento = "eventoInfo";
            }else{
                $classeCardEvento = "alarme";
            }
        }else{
            $classeCardEvento = "normal";
            $textoEstadoEvento = "NORMALIZADO";
        }

        $nomeEventoCard = htmlspecialchars(
            (string)$row['nome_evento'], ENT_QUOTES, 'UTF-8'
        );
        $localEventoCard = htmlspecialchars(
            (string)$row['localizacao'], ENT_QUOTES, 'UTF-8'
        );
        $nivelEventoCard = htmlspecialchars(
            ucfirst((string)$row['nivel_evento']), ENT_QUOTES, 'UTF-8'
        );
        $tokenEventoCard = htmlspecialchars(
            (string)$row['device_token'], ENT_QUOTES, 'UTF-8'
        );
        $canalEventoCard = (int)$row['canal'];
        $idEventoCard = (int)$row['id'];
        $dataEventoCard = htmlspecialchars(
            horaLocal($row['data_hora']), ENT_QUOTES, 'UTF-8'
        );

        $cardsEventos .= "
            <div class='cardSensor cardEvento {$classeCardEvento}'
                 data-id='{$idEventoCard}'
                 onclick='abrirModalEvento({$idEventoCard})'
                 title='Clique para configurar este evento'>
                <div class='cardTitulo'>{$icone} {$nomeEventoCard}</div>
                <div class='cardValor'>📍 {$localEventoCard}</div>
                <div class='cardValor'>🔌 Canal {$canalEventoCard}</div>
                <div class='cardValor'>⚑ Nível: {$nivelEventoCard}</div>
                <div class='cardValor'>🕒 {$dataEventoCard}</div>
                <div class='cardStatus'>{$textoEstadoEvento}</div>
            </div>
        ";

        /* =============================================
           HTML DA TABELA DE EVENTOS
        ============================================= */
        $classeLinhaEvento = "";

        if(
            !$offline &&
            intval($row['estado']) === 1 &&
            $row['nivel_evento'] === "Crítico"
        ){
            $classeLinhaEvento = "alarme";
        }


        $htmlEventos .= "

            <tr
                data-id='{$row['id']}'
                class='{$classeLinhaEvento}'
                style='background:$cor;'
            >

            <td class='dragHandle'>
                ☰
            </td>

            <td>
                {$icone} {$row['nome_evento']}
            </td>

            <td>
                {$row['localizacao']}
            </td>

            <td>
                {$row['nivel_evento']}
            </td>

            <td>
                {$status}
            </td>

            <td>
                 " . horaLocal($row['data_hora']) . "
            </td>

            <td>

                <button
                    type='button'
                    class='btnConfig'
                    onclick='abrirModalEvento({$row['id']})'
                >
                    ⚙️
                </button>

            </td>

            <td>

                <button
                    type='button'
                    class='btnExcluir'
                    onclick='excluirEvento({$row['id']})'
                >
                    🗑️
                </button>

            </td>

        </tr>

        ";

    }

}
/* mensagem de erro */

/* =====================================================
   AVISO DA ABA DE SENSORES
===================================================== */

if($erroSensores){

    $avisoSensores = "

    <tr>

        <td colspan='10'
            style='background:#b71c1c;
                   color:white;
                   text-align:center;
                   font-weight:bold;
                   font-size:18px;'>

            ⚠ EXISTEM SENSORES SEM COMUNICAÇÃO

        </td>

    </tr>

    ";

    $html = $avisoSensores . $html;

}


/* =====================================================
   AVISO DA ABA DE EVENTOS
===================================================== */

if($erroEventos){

    $avisoEventos = "

    <tr>

        <td colspan='8'
            style='background:#b71c1c;
                   color:white;
                   text-align:center;
                   font-weight:bold;
                   font-size:18px;'>

            ⚠ EXISTEM SENSORES DE EVENTOS SEM COMUNICAÇÃO

        </td>

    </tr>

    ";

    $htmlEventos = $avisoEventos . $htmlEventos;

}

$dados = [

    "tabela" =>
        str_replace("\n","",$html),

    "eventos" =>
        str_replace("\n","",$htmlEventos),

    "cards" =>
        str_replace("\n","",$cards),

    "cardsEventos" =>
        str_replace("\n","",$cardsEventos),

    "alarmeEvento" =>
        $alarmeSonoroEvento,

    "alarmeAmbiental" =>
        $alarmeSonoroAmbiental

];

echo "data: " . json_encode($dados) . "\n\n";

flush();

sleep(1);

}
?>
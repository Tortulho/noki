# Biblioteca `time` — Manual de utilização

A biblioteca `time` permite criar e manipular instantes temporais no Noki. Cada objeto guarda internamente um instante absoluto representado em **nanossegundos desde o Unix Epoch** (`1970-01-01 00:00:00 UTC`).

A biblioteca distingue duas famílias de operações:

- **Absolutas** (`getms`, `setms`, `getsec`, `setsec`, etc.): trabalham com o tempo total decorrido desde o Unix Epoch.
- **Relativas** (`getRelativems`, `setRelativems`, etc.): trabalham apenas com um componente da data/hora local, preservando os restantes componentes.

Os componentes de calendário (`year`, `month`, `day`, `hour`, `min`, `sec`) são apresentados no fuso horário local da máquina onde o Noki está a correr.

## 1. Importar a biblioteca

```noki
import time
```

## 2. Criar objetos temporais

### Instante atual

`time.now()` cria um objeto com a data e hora atuais do sistema.

```noki
import time

current = time.now()
say(current.formatted())
```

### Criar a partir de componentes de calendário

A forma com oito argumentos recebe, por esta ordem:

`ano, mês, dia, hora, minuto, segundo, milissegundo, nanossegundo`

O último argumento representa a parte de nanossegundos que sobra depois dos milissegundos, no intervalo de `0` a `999999`.

```noki
birthday = time.create(2000, 5, 20, 14, 30, 0, 125, 500)
say(birthday.formatted())
```

Também é possível fornecer os oito componentes num vetor:

```noki
birthday = time.create([2000, 5, 20, 14, 30, 0, 125, 500])
```

### Criar a partir de um timestamp

Um argumento inteiro é interpretado como um timestamp absoluto em **nanossegundos**. Um argumento `float` é interpretado como segundos desde o Unix Epoch.

```noki
from_ns = time.create(1000000000)   # 1 segundo depois do Unix Epoch
from_sec = time.create(1.5)         # 1,5 segundos depois do Unix Epoch
```

Sem argumentos, `time.create()` cria o instante zero do Unix Epoch. Também é possível criar uma cópia temporal a partir de outro objeto:

```noki
copy = time.create(current)
```

`time.set(...)` existe como alias de `time.create(...)` na interface da biblioteca. Nos objetos temporais, `object.set(...)` é, por sua vez, um método mutável que substitui o instante desse objeto.

## 3. Getters absolutos — totais desde o Unix Epoch

Estes métodos devolvem a quantidade total da unidade desde `1970-01-01 00:00:00 UTC`. **Não devolvem o componente visível no relógio.**

| Método | Tipo devolvido | Significado |
|---|---|---|
| `getns()` | `int` | Nanossegundos totais desde o Unix Epoch |
| `getms()` | `int` | Milissegundos totais desde o Unix Epoch |
| `getsec()` | `int` | Segundos totais desde o Unix Epoch |
| `getsec_float()` | `float` | Segundos totais, incluindo a fração decimal |
| `getmin()` | `int` | Minutos totais desde o Unix Epoch |
| `getmin_float()` | `float` | Minutos totais, incluindo a fração decimal |

Exemplo:

```noki
instant = time.now()

say(instant.getns())
say(instant.getms())
say(instant.getsec())
say(instant.getsec_float())
say(instant.getmin())
say(instant.getmin_float())
```

As versões inteiras devolvem o número inteiro de unidades completas. As versões `_float` preservam a parte fracionária.

### Setters absolutos

Os setters absolutos substituem o instante completo. Não alteram apenas o campo correspondente do relógio.

| Método | Argumento | Significado |
|---|---|---|
| `setns(value)` | `int` | Define o timestamp em nanossegundos totais |
| `setms(value)` | `int` | Define o timestamp em milissegundos totais |
| `setsec(value)` | `int` | Define o timestamp em segundos totais |
| `setsec_float(value)` | `int` ou `float` | Define o timestamp em segundos, com fração |
| `setmin(value)` | `int` | Define o timestamp em minutos totais |
| `setmin_float(value)` | `int` ou `float` | Define o timestamp em minutos, com fração |

```noki
instant = time.now()

instant.setms(1000)          # instante passa a ser 1 segundo após o Unix Epoch
instant.setsec(60)           # instante passa a ser 60 segundos após o Unix Epoch
instant.setsec_float(60.25)  # instante passa a ser 60,25 segundos após o Unix Epoch
instant.setmin(2)            # instante passa a ser 2 minutos após o Unix Epoch
instant.setmin_float(2.5)    # instante passa a ser 2,5 minutos após o Unix Epoch
```

O método geral `set(...)` aceita as mesmas formas de criação: um timestamp inteiro em nanossegundos, segundos em `float`, outro objeto `time`, um vetor de oito componentes ou oito componentes passados separadamente.

```noki
instant.set(5000000000)
instant.set(2026, 12, 26, 12, 0, 0, 0, 0)
```

## 4. Getters relativos — componentes da data/hora local

Os getters relativos devolvem apenas o componente atual do objeto temporal.

| Método | Tipo devolvido | Intervalo / significado |
|---|---|---|
| `getRelativeyear()` | `int` | Ano, por exemplo `2026` |
| `getRelativemonth()` | `int` | Mês, de `1` a `12` |
| `getRelativeday()` | `int` | Dia do mês |
| `getRelativehour()` | `int` | Hora, de `0` a `23` |
| `getRelativemin()` | `int` | Minuto, de `0` a `59` |
| `getRelativesec()` | `int` | Segundo, de `0` a `59` |
| `getRelativems()` | `int` | Milissegundo, de `0` a `999` |
| `getRelativens()` | `int` | Nanossegundos restantes dentro do milissegundo, de `0` a `999999` |

Exemplo:

```noki
instant = time.now()

say(instant.getRelativeyear())
say(instant.getRelativemonth())
say(instant.getRelativeday())
say(instant.getRelativehour())
say(instant.getRelativemin())
say(instant.getRelativesec())
say(instant.getRelativems())
say(instant.getRelativens())
```

Para compatibilidade, `getyear()`, `getmonth()`, `getday()` e `gethour()` também estão disponíveis. São getters de componentes de calendário/relógio, não totais desde o Unix Epoch. `gethour()` equivale a `getRelativehour()`.

### Setters relativos

Os setters relativos substituem apenas o componente indicado e preservam os outros componentes do instante.

| Método | Intervalo aceite |
|---|---|
| `setRelativeyear(value)` | Ano suportado pela plataforma |
| `setRelativemonth(value)` | `1` a `12` |
| `setRelativeday(value)` | `1` a `31`, desde que a data exista |
| `setRelativehour(value)` | `0` a `23` |
| `setRelativemin(value)` | `0` a `59` |
| `setRelativesec(value)` | `0` a `59` |
| `setRelativems(value)` | `0` a `999` |
| `setRelativens(value)` | `0` a `999999` |

```noki
instant = time.now()

instant.setRelativehour(8)
instant.setRelativemin(30)
instant.setRelativesec(0)
instant.setRelativems(250)
instant.setRelativens(500)
```

Ao alterar o mês ou o ano, se o dia atual deixar de existir nesse mês/ano, o dia é ajustado para o último dia válido. Por exemplo, ao passar de 31 de janeiro para fevereiro, o dia é ajustado para 28 ou 29. `setRelativeday()` exige que a combinação final seja uma data válida.

`setRelativems()` preserva os nanossegundos restantes dentro do milissegundo. `setRelativens()` preserva o milissegundo e substitui apenas os nanossegundos restantes.

## 5. Representação formatada

`formatted()` devolve um vetor com oito inteiros:

```text
[ano, mês, dia, hora, minuto, segundo, milissegundo, nanossegundo_restante]
```

Exemplo:

```noki
instant = time.now()
parts = instant.formatted()
say(parts)
```

O nome antigo `formated()` (com um único `t`) também está registado como alias de `formatted()`.

## 6. Adicionar tempo

Os métodos `add...` incrementam o instante atual do objeto, em vez de o substituir.

| Método | Comportamento |
|---|---|
| `addns(value)` | Adiciona nanossegundos |
| `addms(value)` | Adiciona milissegundos |
| `addsec(value)` | Adiciona segundos |
| `addmin(value)` | Adiciona minutos |
| `addhour(value)` | Adiciona horas (duração de 60 minutos) |
| `addday(value)` | Adiciona dias de 24 horas |
| `addmonth(value)` | Adiciona meses de calendário |
| `addyear(value)` | Adiciona anos de calendário |

```noki
instant = time.now()

instant.addsec(30)
instant.addmin(5)
instant.addhour(1)
instant.addday(2)
instant.addmonth(1)
instant.addyear(1)
```

`addns`, `addms`, `addsec`, `addmin`, `addhour` e `addday` representam durações fixas. Em particular, `addday(1)` adiciona exatamente 24 horas. `addmonth` e `addyear` operam sobre o calendário local; se o dia não existir no mês de destino, é ajustado para o último dia desse mês.

## 7. Consultar componentes da hora atual sem criar um objeto

A biblioteca disponibiliza funções estáticas que consultam diretamente a hora atual do sistema:

```noki
say(time.getrealtimeyear())
say(time.getrealtimemonth())
say(time.getrealtimeday())
say(time.getrealtimehour())
say(time.getrealtimemin())
say(time.getrealtimesec())
```

Estas funções não recebem argumentos e devolvem componentes do calendário/relógio local atual.

## 8. Exemplo completo

```noki
import time

# Criar um objeto com a hora atual.
start = time.now()

say("Timestamp em ms:")
say(start.getms())

say("Timestamp em segundos:")
say(start.getsec())
say(start.getsec_float())

say("Componentes locais:")
say(start.getRelativehour())
say(start.getRelativemin())
say(start.getRelativesec())

# Alterar apenas a hora e os minutos, sem alterar a data.
start.setRelativehour(9)
start.setRelativemin(45)

# Avançar 90 segundos.
start.addsec(90)

# Consultar a representação em vetor.
say(start.formatted())

# Criar outro objeto a partir do timestamp absoluto em nanossegundos.
copy = time.create(start.getns())
say(copy.formatted())
```

## 9. Compatibilidade com nomes anteriores

Para facilitar a migração de código antigo, continuam registados estes aliases nos objetos `time`:

- `setin_ns` equivale a substituir a fração de nanossegundos do segundo atual (`0` a `999999999`).
- `setin_ms`, `setin_sec`, `setin_min`, `setin_hour`, `setin_day` e `setin_month` correspondem aos respetivos setters relativos.
- `addin_ns`, `addin_ms`, `addin_sec`, `addin_min`, `addin_hour`, `addin_day`, `addin_month` e `addin_year` correspondem aos respetivos métodos `add...`.

Para código novo, recomenda-se utilizar os nomes `setRelative...` e `add...`.

## 10. Notas importantes

1. Os timestamps absolutos são armazenados em nanossegundos desde o Unix Epoch. Por isso, `time.create(integer)` interpreta o inteiro como **nanossegundos**, não como segundos nem milissegundos.
2. `time.create(float)` interpreta o valor como **segundos** desde o Unix Epoch.
3. Os componentes de calendário são convertidos usando o fuso horário local do sistema.
4. Os setters absolutos substituem o instante inteiro; os setters relativos alteram apenas o componente indicado.
5. Os métodos que alteram objetos recebem valores inteiros, exceto `setsec_float()` e `setmin_float()`, que aceitam inteiros ou `float`.
6. Os valores de calendário e as datas são validados. Um valor fora dos intervalos permitidos produz um erro de runtime.

'use strict';

// Клиент только рисует состояние, присланное сервером, и отправляет действия.

const $ = (id) => document.getElementById(id);
const SESSION_KEY = 'poker-session';
const STREETS = { preflop: 'Префлоп', flop: 'Флоп', turn: 'Тёрн', river: 'Ривер', showdown: 'Итог' };

let socket = null;
let session = loadSession();   // {room, name, token} для возврата после обрыва
let state = null;
let queued = null;             // сообщение, ожидающее открытия соединения
let deadline = 0;              // конец текущего хода по часам performance.now()

// sessionStorage может быть недоступен (приватный режим), поэтому в try/catch.
function loadSession() {
  try { return JSON.parse(sessionStorage.getItem(SESSION_KEY)); } catch { return null; }
}
function saveSession(value) {
  session = value;
  try {
    if (value) sessionStorage.setItem(SESSION_KEY, JSON.stringify(value));
    else sessionStorage.removeItem(SESSION_KEY);
  } catch { /* возврат после перезагрузки страницы не сработает, игра продолжается */ }
}

// ---------- соединение ----------

function connect() {
  const protocol = location.protocol === 'https:' ? 'wss' : 'ws';
  const ws = new WebSocket(`${protocol}://${location.host}/ws`);
  socket = ws;

  ws.onopen = () => {
    if (ws !== socket) return;
    $('offline').hidden = true;
    if (session) {
      send({ type: 'join', room: session.room, name: session.name, token: session.token });
    } else if (queued) {
      send(queued);
    }
    queued = null;
  };
  ws.onmessage = (event) => { if (ws === socket) handle(JSON.parse(event.data)); };
  ws.onclose = () => {
    if (ws !== socket) return;
    socket = null;
    $('offline').hidden = false;
    setTimeout(() => { if (!socket) connect(); }, 1500);
  };
}

function send(message) {
  if (socket && socket.readyState === WebSocket.OPEN) {
    socket.send(JSON.stringify(message));
    return true;
  }
  queued = message.type === 'create' || message.type === 'join' ? message : null;
  return false;
}

function handle(message) {
  switch (message.type) {
    case 'joined':
      saveSession({ room: message.room, name: message.name, token: message.token });
      break;
    case 'state':
      state = message;
      deadline = performance.now() + message.turnTimeLeftMs;
      render();
      break;
    case 'error':
      showError(message.message);
      if (message.code === 'no_room' || message.code === 'join_failed' || message.code === 'replaced') {
        leave();
      } else if (state) {
        render();   // снова включаем кнопки
      }
      break;
  }
}

// Выход из комнаты: закрываем соединение (сервер сбросит карты) и открываем новое.
function leave() {
  saveSession(null);
  state = null;
  queued = null;
  const old = socket;
  socket = null;
  if (old) old.close();
  show('home');
  connect();
}

// ---------- отрисовка ----------

function show(screen) {
  for (const id of ['home', 'lobby', 'table']) $(id).hidden = id !== screen;
}

let toastTimer = 0;
function showError(text) {
  $('toast').textContent = text;
  $('toast').hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { $('toast').hidden = true; }, 3500);
}

// Имена игроков вставляются только через textContent, поэтому HTML в них не выполняется.
function el(tag, className, text) {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text !== undefined) node.textContent = text;
  return node;
}

function cardImage(code) {
  const img = el('img');
  img.src = `cards/${code}.svg`;
  img.alt = code === 'back' ? 'закрытая карта' : code.replace('T', '10').replace('c', '♣').replace('d', '♦').replace('h', '♥').replace('s', '♠');
  return img;
}

function seatStatus(p) {
  if (p.eliminated) return 'выбыл';
  if (!p.connected) return 'не в сети';
  if (p.folded) return 'сбросил';
  if (p.allIn) return 'ва-банк';
  if (state.handActive && !p.hasCards) return 'ждёт раздачу';
  return p.bet > 0 ? `ставка ${p.bet}` : '';
}

function seatContent(node, p, withCards) {
  node.classList.toggle('active', p.id === state.currentPlayer);
  node.classList.toggle('out', p.folded || p.eliminated || !p.connected);
  const name = el('div', 'name', p.name);
  if (p.id === state.dealer) name.append(el('span', 'dealer', 'D'));
  const parts = [];
  if (withCards) {
    const backs = el('div', 'backs');
    if (p.hasCards) backs.append(cardImage('back'), cardImage('back'));
    parts.push(backs);
  }
  parts.push(name, el('div', 'stack', `Фишки: ${p.stack}`), el('div', 'tag', seatStatus(p)));
  node.replaceChildren(...parts);
}

function render() {
  if (!state) return;
  const me = state.players.find((p) => p.id === state.you);
  if (!me) return;

  if (state.street === 'waiting') renderLobby();
  else renderTable(me);
}

function renderLobby() {
  show('lobby');
  $('lobby-code').textContent = state.room;
  $('lobby-players').replaceChildren(...state.players.map((p) =>
    el('li', '', `${p.name}${p.id === state.you ? ' (вы)' : ''}${p.connected ? '' : ' — не в сети'}`)));
  $('lobby-start').disabled = !state.canStart;
  $('lobby-hint').textContent = state.canStart ? '' : 'Ждём второго игрока…';
}

function renderTable(me) {
  show('table');
  $('table-code').textContent = state.room;
  $('street').textContent = STREETS[state.street] || '';
  $('pot').textContent = state.pot;

  // Соперники идут по кругу, начиная со следующего за мной.
  const mine = state.players.indexOf(me);
  const others = [...state.players.slice(mine + 1), ...state.players.slice(0, mine)];
  $('opponents').replaceChildren(...others.map((p) => {
    const node = el('div', 'seat');
    seatContent(node, p, true);
    return node;
  }));

  $('board').replaceChildren(...[0, 1, 2, 3, 4].map((i) =>
    state.board[i] ? cardImage(state.board[i]) : el('div', 'slot')));
  $('my-cards').replaceChildren(...(me.cards || []).map(cardImage));
  $('my-cards').style.opacity = me.folded ? 0.4 : 1;
  seatContent($('my-info'), me, false);

  const myTurn = state.currentPlayer === state.you;
  const current = state.players.find((p) => p.id === state.currentPlayer);
  $('status').textContent = !state.handActive ? ''
    : myTurn ? 'Ваш ход'
    : current ? `Ходит ${current.name}` : '';
  $('timer').hidden = !state.handActive;

  renderResult();
  renderActions(me, myTurn);
}

function renderResult() {
  const finished = !state.handActive;
  $('result').hidden = !finished;
  if (!finished) return;

  const lines = state.winners.map((w) =>
    `${w.name} выигрывает ${w.amount}${w.combo ? ` · ${w.combo}` : ''}`);
  const alive = state.players.filter((p) => p.stack > 0);
  const gameOver = alive.length === 1 && state.players.length > 1;
  if (gameOver) lines.push(`Игра окончена, победил ${alive[0].name}. Для новой партии создайте комнату.`);

  $('result-text').replaceChildren(...lines.map((line) => el('div', '', line)));
  $('next').disabled = !state.canStart;
  $('next').hidden = gameOver;
}

function renderActions(me, myTurn) {
  $('actions').hidden = !state.handActive;
  const toCall = Math.min(state.toCall, me.stack);
  $('call').textContent = state.toCall > 0 ? `Колл ${toCall}` : 'Чек';

  const maxRaise = me.stack - state.toCall;
  const canRaise = maxRaise >= state.minRaise;
  $('raise-amount').min = state.minRaise;
  $('raise-amount').max = Math.max(maxRaise, state.minRaise);

  $('fold').disabled = !myTurn;
  $('call').disabled = !myTurn;
  $('allin').disabled = !myTurn;
  $('raise').disabled = !myTurn || !canRaise;
  $('allin').textContent = `Ва-банк ${me.stack}`;
}

// Таймер идёт локально от присланного остатка: часы устройств могут расходиться с сервером.
setInterval(() => {
  if (!state || !state.handActive) return;
  const left = Math.max(0, deadline - performance.now());
  $('timer-bar').style.width = `${(100 * left) / state.turnTimeTotalMs}%`;
  $('timer-text').textContent = `${Math.ceil(left / 1000)} с`;
  $('timer').classList.toggle('urgent', left < 10000);
}, 200);

// ---------- действия пользователя ----------

function act(action, amount) {
  const message = { type: 'action', action };
  if (amount !== undefined) message.amount = amount;
  // Блокируем кнопки до ответа сервера, чтобы двойное нажатие не отправило два хода.
  if (send(message)) for (const id of ['fold', 'call', 'raise', 'allin']) $(id).disabled = true;
}

$('create').onclick = () => send({ type: 'create', name: $('name').value.trim() });

$('join-form').onsubmit = (event) => {
  event.preventDefault();
  const room = $('code').value.trim();
  if (!/^\d{4}$/.test(room)) return showError('Введите 4 цифры кода комнаты');
  send({ type: 'join', room, name: $('name').value.trim() });
};

$('lobby-start').onclick = () => send({ type: 'start' });
$('next').onclick = () => send({ type: 'start' });
$('fold').onclick = () => act('fold');
$('call').onclick = () => act(state.toCall > 0 ? 'call' : 'check');
$('allin').onclick = () => act('allin');
$('raise').onclick = () => {
  const me = state.players.find((p) => p.id === state.you);
  const amount = Number($('raise-amount').value);
  const max = me.stack - state.toCall;
  if (!Number.isInteger(amount) || amount < state.minRaise || amount > max) {
    return showError(`Рейз: целое число от ${state.minRaise} до ${max}`);
  }
  act('raise', amount);
};

for (const button of document.querySelectorAll('.leave')) button.onclick = leave;

// Телефон после разблокировки: переподключаемся сразу, не дожидаясь таймера.
document.addEventListener('visibilitychange', () => {
  if (document.visibilityState === 'visible' && !socket) connect();
});

show('home');
connect();

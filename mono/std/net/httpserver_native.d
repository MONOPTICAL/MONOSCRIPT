module mono.std.net.httpserver_native;

// Разбор запроса (сам разбор в httpserver.c) и общее состояние сервера: кто сейчас занят и пора ли заканчивать

import mono.std.core.abi : MsArray, MsResult, resultOk, resultErr, stringFromBytes;
import mono.std.core.handles : MsHandle;
import mono.std.core.sync;
import mono.std.net.connect_native : ms_connect_left;
import mono.std.net.http_native : ms_http_body, ms_http_fields;
import core.stdc.string : strlen;

private struct Parser;

extern(C) nothrow @nogc:

private
{
    void* GC_malloc(size_t size);
    int ms_httpd_feed_bytes(Parser*, const void* data, int length);
    int ms_httpd_number(const Parser*, int what);
    const(char)* ms_httpd_error(const Parser*);
    const(char)* ms_httpd_method_name(const Parser*);
    const(char)* ms_httpd_bytes(const Parser*, int which, size_t* length);
    void ms_httpd_body_taken(Parser*);
}

// Байты input[from .. to]. Ответ: сколько из них взято. Код ошибки это готовый статус HTTP
MsResult!int* ms_httpd_feed(Parser* parser, MsArray* input, int from, int to)
{
    if (parser is null || from < 0 || to < from || to > input.length) return resultErr!int(500, "invalid range");
    const taken = ms_httpd_feed_bytes(parser, cast(const(char)*) input.data + from, to - from);
    if (taken < 0) return resultErr!int(ms_httpd_number(parser, 0), ms_httpd_error(parser));
    return resultOk!int(taken);
}

char* ms_httpd_method(Parser* parser)
{
    auto name = ms_httpd_method_name(parser);
    return stringFromBytes(name, strlen(name));
}

char* ms_httpd_target(Parser* parser)
{
    size_t length;
    auto text = ms_httpd_bytes(parser, 0, &length);
    return stringFromBytes(text, length);
}

void ms_httpd_headers(Parser* parser, MsArray* output)
{
    size_t length;
    auto text = ms_httpd_bytes(parser, 1, &length);
    ms_http_fields(output, text, length);
}

// Пришедшая часть тела. Второй раз те же байты не отдаст
void ms_httpd_take(Parser* parser, MsArray* output)
{
    size_t length;
    auto bytes = ms_httpd_bytes(parser, 2, &length);
    ms_http_body(output, bytes, length);
    ms_httpd_body_taken(parser);
}

// Один объект на все копии Server. Место в slots есть у каждой рабочей задачи
struct Gate
{
    MsMutex lock;
    MsCond changed;
    MsHandle* listener;
    MsHandle** slots; // соединение задачи, null: ждёт клиента
    bool* busy;       // запрос выполняется, при остановке его ждут
    int workers, connected;
    bool stopping, finished;
}

Gate* ms_gate_new()
{
    auto gate = cast(Gate*) GC_malloc(Gate.sizeof);
    msMutexInit(&gate.lock);
    msCondInit(&gate.changed);
    return gate;
}

// 0, если сервер уже остановлен или слушает
int ms_gate_listen(Gate* gate, MsHandle* listener)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    if (gate.stopping || gate.listener !is null) return 0;
    gate.listener = listener;
    return 1;
}

MsHandle* ms_gate_listener(Gate* gate)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    return gate.listener;
}

// 0, если serve уже вызвана
int ms_gate_start(Gate* gate, int workers)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    if (gate.workers != 0 || workers <= 0) return 0;
    gate.slots = cast(MsHandle**) GC_malloc(workers * (MsHandle*).sizeof);
    gate.busy = cast(bool*) GC_malloc(workers);
    gate.workers = workers;
    return 1;
}

// Клиент подключился. 0: сервер останавливается
int ms_gate_enter(Gate* gate, int slot, MsHandle* connection)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    if (gate.stopping) return 0;
    gate.slots[slot] = connection;
    gate.busy[slot] = false;
    ++gate.connected;
    return 1;
}

void ms_gate_leave(Gate* gate, int slot)
{
    msLock(&gate.lock);
    gate.slots[slot] = null;
    gate.busy[slot] = false;
    --gate.connected;
    msBroadcast(&gate.changed);
    msUnlock(&gate.lock);
}

// Запрос начался или закончился. 0: после него соединение надо закрыть, потому что сервер останавливается
// или свободных задач нет и другие клиенты ждали бы, пока это соединение простаивает
int ms_gate_busy(Gate* gate, int slot, int busy)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    gate.busy[slot] = busy != 0;
    return !gate.stopping && gate.connected < gate.workers;
}

int ms_gate_stopping(Gate* gate)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    return gate.stopping;
}

// 0: останавливает уже кто-то другой
int ms_gate_stop(Gate* gate)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    if (gate.stopping) return 0;
    gate.stopping = true;
    return 1;
}

// Следующее соединение, которое пора закрыть. all: и занятые тоже. *position сначала 0, после последнего -1
MsHandle* ms_gate_next(Gate* gate, MsArray* position, int all)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    auto at = cast(int*) position.data;
    while (*at < gate.workers)
    {
        const i = (*at)++;
        if (gate.slots[i] !is null && (all || !gate.busy[i])) return gate.slots[i];
    }
    *at = -1;
    return null;
}

// Ждёт, пока уйдут все клиенты, но не дольше срока. Ответ: сколько осталось
int ms_gate_wait(Gate* gate, long deadline)
{
    msLock(&gate.lock);
    scope (exit) msUnlock(&gate.lock);
    while (gate.connected > 0)
    {
        const left = ms_connect_left(deadline);
        if (left < 0) break;
        msWaitFor(&gate.changed, &gate.lock, left == 0 ? -1 : left > int.max ? int.max : cast(int) left);
    }
    return gate.connected;
}

void ms_gate_finish(Gate* gate)
{
    msLock(&gate.lock);
    gate.finished = true;
    msBroadcast(&gate.changed);
    msUnlock(&gate.lock);
}

// serve возвращается только отсюда
void ms_gate_join(Gate* gate)
{
    msLock(&gate.lock);
    while (!gate.finished) msWait(&gate.changed, &gate.lock);
    msUnlock(&gate.lock);
}

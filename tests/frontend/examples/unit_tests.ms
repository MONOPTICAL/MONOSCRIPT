// expect-output: noisy: api
// ms run запускает main и пропускает тесты, ms test запускает только тесты
use
|> mono.tests

[struct]Pod
|   string name = ""
|   i32 restarts = 0

[result<i32>]threshold(string: env) @private
|   if env == "prod"
|   |   return ok(3)
|   if env == "dev"
|   |   return ok(10)
|   return err(1, "unknown env: " + env)

[Pod]pod(string: name, i32: restarts)
|   Pod p = Pod()
|   p.name = name
|   p.restarts = restarts
|   return p

[result<array<string>>]noisy(array<Pod>: pods, string: env)
|   i32 limit = threshold(env)?
|   array<string> names = []
|   for p in pods
|   |   if p.restarts > limit
|   |   |   push(names, p.name)
|   return ok(names)

array<Pod> cluster = [pod("api", 5), pod("db", 0)]

// Тест видит @private функции своего модуля
[void]prod_is_stricter_than_dev() @test
|   assert(threshold("prod").value < threshold("dev").value)

[void]unknown_env_is_an_error() @test
|   assert_err(threshold("staging"))

// Ошибка из ? проваливает тест так же, как паника
[result<void>]flags_only_noisy_pods() @test
|   names ^= noisy(cluster, "prod")?
|   assert_eq(len(names), 1)
|   assert(names[0] == "api", "api restarts more than 3 times")
|   return ok()

[result<void>]dev_tolerates_more_restarts() @test
|   names ^= noisy(cluster, "dev")?
|   assert_eq(len(names), 0)
|   return ok()

// Вместо параметризации: таблица и цикл
[void]thresholds_table() @test
|   array<string> envs = ["prod", "dev"]
|   array<i32> limits = [3, 10]
|   for i in range(len(envs))
|   |   assert_eq(threshold(envs[i]).value, limits[i])

[void]firstOfEmpty()
|   array<Pod> empty = []
|   echo(empty[0].name)

[void]empty_cluster_index_panics() @test
|   assert_panics(firstOfEmpty)

[i32]main()
|   names ^= noisy(cluster, "prod")? else: echo(error.error); return 1
|   for name in names
|   |   echo("noisy: " + name)
|   return 0

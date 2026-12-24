;; Складывает все байты входа и отдаёт число.
(module
  ;; 2 страницы по 64 КиБ: первая вход, вторая выход
  (memory (export "memory") 2)

  ;; окно начинается с байта 0
  (func (export "mvm_window_v1") (result i32)
    (i32.const 0))

  (func (export "mvm_run_v1") (param $n i32) (result i32)
    (local $i i32)
    (local $sum i32)
    (block $done
      (loop $next
        (br_if $done (i32.ge_u (local.get $i) (local.get $n)))          ;; i >= n: выходим
        (local.set $sum
          (i32.add (local.get $sum) (i32.load8_u (local.get $i))))      ;; sum += вход[i]
        (local.set $i (i32.add (local.get $i) (i32.const 1)))           ;; i += 1
        (br $next)))
    (i32.store (i32.const 65536) (local.get $sum))                      ;; кладём число в начало выхода
    (i32.const 4)))                                                     ;; ответ занял 4 байта

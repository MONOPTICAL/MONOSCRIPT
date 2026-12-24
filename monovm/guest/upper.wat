;; Делает маленькие латинские буквы большими и отдаёт байты.
(module
  (memory (export "memory") 2)

  (func (export "mvm_window_v1") (result i32)
    (i32.const 0))

  (func (export "mvm_run_v1") (param $n i32) (result i32)
    (local $i i32)
    (local $c i32)
    (block $done
      (loop $next
        (br_if $done (i32.ge_u (local.get $i) (local.get $n)))
        (local.set $c (i32.load8_u (local.get $i)))                     ;; c = вход[i]
        (if (i32.and (i32.ge_u (local.get $c) (i32.const 97))           ;; 'a' <= c <= 'z'
                     (i32.le_u (local.get $c) (i32.const 122)))
          (then (local.set $c (i32.sub (local.get $c) (i32.const 32)))))
        (i32.store8 offset=65536 (local.get $i) (local.get $c))         ;; выход[i] = c
        (local.set $i (i32.add (local.get $i) (i32.const 1)))
        (br $next)))
    (local.get $n)))                                                    ;; выход той же длины, что вход

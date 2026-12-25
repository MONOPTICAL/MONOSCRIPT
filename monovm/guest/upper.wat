;; Делает маленькие латинские буквы большими прямо в буфере и отдаёт их как текст.
;; Буфер от demo: 8 байт под ответ, 4 байта длины, потом сами байты
(module
  (memory (export "memory") 32)

  (func (export "mvm_alloc_v2") (param $size i32) (result i32)
    (i32.const 1024))

  (func (export "mvm_run") (param $p i32) (result i32)
    (local $i i32)
    (local $at i32)
    (local $c i32)
    (block $done
      (loop $next
        (br_if $done (i32.ge_u (local.get $i) (i32.load offset=8 (local.get $p))))
        (local.set $at (i32.add (local.get $p) (local.get $i)))
        (local.set $c (i32.load8_u offset=12 (local.get $at)))          ;; c = байт[i]
        (if (i32.and (i32.ge_u (local.get $c) (i32.const 97))           ;; 'a' <= c <= 'z'
                     (i32.le_u (local.get $c) (i32.const 122)))
          (then (local.set $c (i32.sub (local.get $c) (i32.const 32)))))
        (i32.store8 offset=12 (local.get $at) (local.get $c))           ;; байт[i] = c
        (local.set $i (i32.add (local.get $i) (i32.const 1)))
        (br $next)))
    (i32.store (local.get $p) (i32.add (local.get $p) (i32.const 12)))  ;; где текст
    (i32.load offset=8 (local.get $p))))                                ;; какой он длины

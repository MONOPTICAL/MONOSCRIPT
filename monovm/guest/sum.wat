;; Складывает байты и отдаёт число.
;; Буфер от demo: 8 байт под ответ, 4 байта длины, потом сами байты
(module
  (memory (export "memory") 32)

  ;; место под буфер: всё после первого килобайта. Сколько просят, не смотрим: границы проверит хост
  (func (export "mvm_alloc_v2") (param $size i32) (result i32)
    (i32.const 1024))

  (func (export "mvm_run") (param $p i32) (result i32)
    (local $i i32)
    (local $sum i32)
    (block $done
      (loop $next
        (br_if $done (i32.ge_u (local.get $i) (i32.load offset=8 (local.get $p)))) ;; i >= длины: выходим
        (local.set $sum
          (i32.add (local.get $sum)
                   (i32.load8_u offset=12 (i32.add (local.get $p) (local.get $i))))) ;; sum += байт[i]
        (local.set $i (i32.add (local.get $i) (i32.const 1)))                        ;; i += 1
        (br $next)))
    (i32.store (local.get $p) (local.get $sum))                                      ;; число в начало буфера
    (i32.const 0)))                                                                  ;; текста нет

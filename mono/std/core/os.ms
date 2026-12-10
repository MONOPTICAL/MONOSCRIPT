[namespace]os
|   // Аргументы командной строки без имени программы: ./app a b и ms run app.ms a b дают ["a", "b"]
|   [array<string>]args()
|   |   return ms_os_args()
|   
|   

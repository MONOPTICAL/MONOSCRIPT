// The process and its environment
[namespace]os
|   // Command line arguments without the program name: both ./app a b and ms run app.ms a b give ["a", "b"]
|   [array<string>]args()
|   |   return ms_os_args()
|   
|   

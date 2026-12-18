[namespace]time
|   [string]current()
|   |   return ms_current_time()
|   
|   [string]date()
|   |   return ms_current_date()
|   
|   [string]local()
|   |   return ms_local_time()
|   
|   [string]utc()
|   |   return ms_utc_time()
|   
|   [void]sleep(i32: seconds)
|   |   ms_sleep(seconds)
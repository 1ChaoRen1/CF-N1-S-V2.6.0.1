// 请求数据结构（76 字节）
struct request_data {
    char *query_string;      // 0x00
    char *request_method;    // 0x04
    char *content_type;      // 0x08
    char *content_length;    // 0x0C
    char *script_name;       // 0x10
    char *request_uri;       // 0x14
    char *document_uri;      // 0x18
    char *document_root;     // 0x1C
    char *server_protocol;   // 0x20
    char *https;             // 0x24
    char *remote_addr;       // 0x28
    char *remote_port;       // 0x2C
    char *server_addr;       // 0x30
    char *server_port;       // 0x34
    char *server_name;       // 0x38
    char *http_host;         // 0x3C
    char *user_agent;        // 0x40
    char *http_cookie;       // 0x44
    // ...
};

// 系统状态
enum {
    STATE_NORMAL = 0,       // 普通 JSON 请求
    STATE_DOWNLOAD = 1,     // 配置备份/下载
    STATE_LOAD_CONFIG = 2,  // 加载配置
    STATE_UPGRADE = 3,      // 固件升级
    STATE_UPLOAD = 4,       // 文件上传
    STATE_UPLOAD_PIC = 5,   // 图片上传
    STATE_SUITE_UPGRADE = 6 // 套件升级
};

// 初始化阶段
int webcfg_main(void) {
    // 分配大量栈空间（约 1MB），保存寄存器
    // 初始化多个缓冲区
    memset(buf1, 0, 0x50);      // 80 字节
    memset(buf2, 0, 0x40);      // 64 字节
    memset(buf3, 0, 0x20);      // 32 字节
    memset(buf4, 0, 0x3FFD);    // 16KB 大缓冲区
    memset(buf5, 0, 0x100);     // 256 字节
    memset(buf6, 0, 0x21);      // 33 字节
    memset(buf7, 0, 0x90);      // 144 字节
    
    // 设置日志输出到 stderr
    stderr_ptr = &stderr;
    
    // 记录启动日志
    fprintf(stderr, "[cgi_main.c,webcfg_main,527]: Starting web-management CGI server...\n");
    syslog(LOG_INFO, "Starting web-management CGI server...");
    
    // 初始化 UCI 配置系统
    uci_start();
    int config_done = uci_config_get_single_int("mbox.management.config_done");
    if (config_done < 1) {
        config_done_flag = 1;  // 标记配置未完成
    }
    uci_end();
    
    // 初始化 FastCGI
    int ret = FCGX_Init();
    if (ret < 0) {
        fprintf(stderr, "[cgi_main.c,webcfg_main,538]: fcgi initialization fail\n");
        syslog(LOG_ERR, "fcgi initialization fail, can not continue");
        return -1;
    }
    
    // 构建监听地址 127.0.0.1:9002
    char listen_addr[...];
    sprintf(listen_addr, "127.0.0.1:9002");
    
    // 打开 FastCGI Socket
    int sock = FCGX_OpenSocket(listen_addr, -1);
    if (sock < 0) {
        fprintf(stderr, "[cgi_main.c,webcfg_main,546]: Fail to open fcgi socket\n");
        syslog(LOG_ERR, "Fail to open fcgi socket, can not continue");
        return -1;
    }
    
    // 设置 socket 为非阻塞模式
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    
    // 初始化 FCGI 请求结构
    FCGX_InitRequest(&request, sock, 0);
    // 主循环：持续接受并处理 FastCGI 请求








    // 主请求处理循环
    while (1) {
        // 初始化 blob 消息缓冲区（OpenWrt libubox）
        blob_buf_init(&blob_buf1, 0);
        blob_buf_init(&blob_buf2, 0);
        
        // 接受新的 FCGI 请求
        int accept_ret = FCGX_Accept_r(&request);
        if (accept_ret < 0) {
            return 0;  // 接受失败，退出
        }
        
        // 初始化请求数据结构（76 字节）
        memset(request_data, 0, 0x4C);
        
        // 获取所有 FCGI 环境变量
        request_data->query_string    = FCGX_GetParam("QUERY_STRING",    request.envp);
        request_data->request_method  = FCGX_GetParam("REQUEST_METHOD",  request.envp);
        request_data->content_type    = FCGX_GetParam("CONTENT_TYPE",    request.envp);
        request_data->content_length  = FCGX_GetParam("CONTENT_LENGTH",  request.envp);
        request_data->script_name     = FCGX_GetParam("SCRIPT_NAME",     request.envp);
        request_data->request_uri     = FCGX_GetParam("REQUEST_URI",     request.envp);
        request_data->document_uri    = FCGX_GetParam("DOCUMENT_URI",    request.envp);
        request_data->document_root   = FCGX_GetParam("DOCUMENT_ROOT",   request.envp);
        request_data->server_protocol = FCGX_GetParam("SERVER_PROTOCOL", request.envp);
        request_data->https           = FCGX_GetParam("HTTPS",           request.envp);
        request_data->remote_addr     = FCGX_GetParam("REMOTE_ADDR",     request.envp);
        request_data->remote_port     = FCGX_GetParam("REMOTE_PORT",     request.envp);
        request_data->server_addr     = FCGX_GetParam("SERVER_ADDR",     request.envp);
        request_data->server_port     = FCGX_GetParam("SERVER_PORT",     request.envp);
        request_data->server_name     = FCGX_GetParam("SERVER_NAME",     request.envp);
        request_data->http_host       = FCGX_GetParam("HTTP_HOST",       request.envp);
        request_data->user_agent      = FCGX_GetParam("USER_AGENT",      request.envp);
        request_data->http_cookie     = FCGX_GetParam("HTTP_COOKIE",     request.envp);

        // 验证请求有效性
        if (remote_addr == NULL || remote_addr[0] == '\0' ||
            document_uri == NULL || document_uri[0] == '\0') {
            response_404(request);  // 返回 404
            goto cleanup;
        }
        
        // 保存 DOCUMENT_URI 到全局变量
        global_document_uri = document_uri;
        
        // ========== 路由 1: /cgi-bin/iswifi ==========
        if (strncmp(document_uri, "/cgi-bin/iswifi", 15) == 0) {
            int result = deal_iswifi(query_string, request_data);
            if (result != 0) goto cleanup;
            
            iswifi_output(request, request_data);
            
            // 设置 Session Cookie
            char *session = blobmsg_format_json_with_cb(...);
            if (session) {
                FCGX_FPrintF(request.out,
                    "Status: 200 OK\r\n"
                    "Set-Cookie: COMFAST_SESSIONID=%s; Path=/; Version=1\r\n\r\n",
                    session);
                free(session);
            } else {
                FCGX_FPrintF(request.out,
                    "Status: 200 OK\r\n"
                    "Set-Cookie: COMFAST_SESSIONID=DELETED; "
                    "Expires=Thu, 01-Jan-1970 00:00:01 GMT; Path=/; Version=1\r\n\r\n");
            }
            goto cleanup;
        }
        
        // ========== 路由 2: 其他 /cgi-bin/* 请求 ==========
        if (strncmp(document_uri, "/cgi-bin/", 9) == 0) {
            // 处理普通 CGI 请求
            handle_cgi_request(request, request_data);
            goto cleanup;
        }


        // GET 请求处理（动态 CSS）
        // ========== GET 请求：处理 CSS 动态修改 ==========
        if (strcmp(request_method, "GET") == 0) {
            // 检查是否包含 height= 和 width= 参数
            if (strstr(request_uri, "height=") == NULL) {
                error_code = 1;
                goto send_error;
            }
            if (strstr(request_uri, "width=") == NULL) {
                error_code = 1;
                goto send_error;
            }
            
            char css_path[0x40];
            char height_str[0x20], width_str[0x20];
            memset(css_path, 0, 0x40);
            memset(height_str, 0, 0x20);
            memset(width_str, 0, 0x20);
            
            // 解析 URI 参数
            get_para_from_uri(request_uri, "height=", height_str);
            get_para_from_uri(request_uri, "width=", width_str);
            
            // 获取 CSS 文件路径
            char *css_file = get_css_path_from_uri(document_uri + 9);
            
            // 构建完整路径
            char full_path[...];
            sprintf(full_path, "/www/comfast/%s", css_file);
            
            int height = atoi(height_str);
            int width  = atoi(width_str);
            
            // 修改 CSS 文件中的 height/width 值
            modify_css(full_path, width, height, ...);
            
            // 发送 CSS 响应
            int css_len = strlen(modified_css);
            FCGX_FPrintF(request.out,
                "HTTP/1.1 200 OK\r\n"
                "Server: nginx/1.4.7\r\n"
                "Content-Type: text/css\r\n"
                "Content-Length: %d\r\n"
                "Connection: close\r\n\r\n%s",
                css_len, modified_css);
            goto cleanup;
        }

        // ========== POST 请求处理 ==========
        if (strcmp(request_method, "POST") == 0) {
            // 解析 Content-Length
            unsigned long content_len = strtoul(content_length, NULL, 0);
            
            // 限制 POST 数据大小（最大 640 字节）
            if (content_len > 0x280 || content_len == 0) {
                fprintf(stderr, "[cgi_main.c,webcfg_main,641]: Invalid content length\n");
                syslog(LOG_ERR, "Invalid request of content length: %s", content_length);
                error_code = 1;
                goto send_error;
            }
            
            char *post_data = request_data->query_string;
            
            // 检查系统操作类型
            if (strstr(post_data, "section=system_") != NULL) {
                if (strstr(post_data, "system_config_backup") ||
                    strstr(post_data, "system_account_download") ||
                    strstr(post_data, "system_passwd_download")) {
                    system_state = 1;  // 下载
                }
                else if (strstr(post_data, "system_load_config")) {
                    system_state = 2;  // 加载配置
                }
                else if (strstr(post_data, "system_upgrade") ||
                         strstr(post_data, "system_upgrade_keep")) {
                    system_state = 3;  // 固件升级
                }
                else if (strstr(post_data, "system_upload_file") ||
                         strstr(post_data, "system_upload_account") ||
                         strstr(post_data, "system_upload_passwd") ||
                         strstr(post_data, "system_upload_wxpay_cert_pem") ||
                         strstr(post_data, "system_upload_wxpay_key_pem") ||
                         strstr(post_data, "system_upload_radius_template")) {
                    system_state = 4;  // 文件上传
                }
                else if (strstr(post_data, "system_cluster_upgrade_file")) {
                    system_state = 4;
                }
                else if (strstr(post_data, "system_wl_upload_pic_file")) {
                    system_state = 5;  // 图片上传
                }
                else if (strstr(post_data, "system_suite_upgrade_file_upload")) {
                    system_state = 6;  // 套件升级
                }
            }

            // 处理 multipart/form-data 上传
            if (content_type != NULL && 
                strstr(content_type, "multipart/form-data") != NULL &&
                system_state >= 2) {
                
                char upload_buf[0x400];
                char filename[0x100];
                memset(upload_buf, 0, 0x400);
                memset(filename, 0, 0x100);
                
                // 读取 multipart 头部，解析 filename
                while (content_len > 0) {
                    memset(upload_buf, 0, 0x400);
                    int read_len = (content_len < 0x400) ? content_len : 0x400;
                    char *line = FCGX_GetLine(upload_buf, read_len, request.in);
                    if (line == NULL) break;
                    
                    // 解析 Content-Disposition 头
                    if (strncasecmp(line, "Content-Disposition:", 20) == 0) {
                        char *fname = strstr(line, "filename=");
                        if (fname != NULL) {
                            fname += 10;  // 跳过 'filename="'
                            char *end = strchr(fname, '"');
                            if (end != NULL) {
                                int len = end - fname - 10;
                                strncpy(filename, fname, len);
                            }
                        }
                    }
                    
                    // 空行表示头部结束
                    if (strcmp(line, "\n") == 0 || strcmp(line, "\r\n") == 0) {
                        break;
                    }
                    content_len -= strlen(line);
                }
                
                // 根据文件类型确定保存路径
                char *save_path;
                if (strstr(filename, ".png") || strstr(filename, ".PNG") ||
                    strstr(filename, ".jpg") || strstr(filename, ".JPG") ||
                    strstr(filename, ".jpeg") || strstr(filename, ".JPEG")) {
                    // 图片 -> /tmp/img/
                    if (access("/tmp/img", F_OK) != 0) {
                        mkdir("/tmp/img", 0777);
                    }
                    sprintf(save_path, "/tmp/img/%s", filename);
                } else {
                    strcpy(save_path, "/tmp/bakup.file");
                }
                
                // 处理已存在的 bakup.file
                if (file_exists("/tmp/bakup.file")) {
                    int fd = open("/tmp/bakup.file", O_RDWR);
                    if (fd >= 0) {
                        off_t size = lseek(fd, 0, SEEK_END);
                        lseek(fd, size - 0x7F, SEEK_SET);
                        
                        char tail[0x7F];
                        read(fd, tail, 0x7F);
                        
                        // 查找 boundary 分隔符
                        int pos = 0x7C;
                        for (int i = 0; i < 0x7C; i++) {
                            if (tail[i] == '\r' && tail[i+1] == '\n' &&
                                tail[i+2] == '-' && tail[i+3] == '-') {
                                pos = i;
                                break;
                            }
                        }
                        ftruncate(fd, size - 0x7E + pos);
                        close(fd);
                        
                        if (strcmp(save_path, "/tmp/bakup.file") != 0) {
                            rename("/tmp/bakup.file", save_path);
                        }
                    }
                }
                
                // 写入上传数据
                int out_fd = open(save_path, O_WRONLY|O_CREAT|O_TRUNC, 0777);
                if (out_fd < 0) goto send_error;
                
                while (content_len > 0) {
                    int chunk = (content_len < 0x400) ? content_len : 0x400;
                    char buf[0x400];
                    memset(buf, 0, 0x400);
                    
                    int n = FCGX_GetStr(buf, chunk, request.in);
                    if (n <= 0) break;
                    
                    // 查找 boundary 结束标记
                    if (content_len < 0x400) {
                        for (char *p = buf; p < buf + n - 4; p++) {
                            if (p[0]=='\r' && p[1]=='\n' && p[2]=='-' && p[3]=='-' && p[4]=='-') {
                                *p = '\0';
                                write(out_fd, buf, p - buf);
                                goto upload_done;
                            }
                        }
                    }
                    write(out_fd, buf, n);
                    content_len -= n;
                }
            upload_done:
                close(out_fd);
            }


            // 限制 POST 数据大小
            if (content_len > 0x4000) content_len = 0x3FFF;
            
            // 读取 POST 数据
            memset(post_buf, 0, 0x4000);
            int read_len = FCGX_GetStr(post_buf, content_len, request.in);
            post_buf[read_len] = '\0';
            
            // 解析 JSON
            if (system_state != 0) {
                goto handle_system;  // 系统操作，跳过 JSON 解析
            }
            
            int json_ok = blobmsg_add_json_from_string(&blob_buf1, post_buf);
            if (json_ok == 0) {
                fprintf(stderr, "[cgi_main.c,webcfg_main,682]: Fail to parse JSON\n");
                syslog(LOG_ERR, "Fail to parse JSON from post data: %s", post_buf);
                response_400(request);
                goto cleanup;
            }

        handle_system:
            if (system_state == 1) {
                // ===== 文件下载 =====
                if (download_filename[0] == '\0') {
                    strcpy(download_filename, "bakup.file");
                }
                
                // 发送下载头
                FCGX_FPrintF(request.out,
                    "Content-Disposition: attachment; filename=\"%s\"\r\n"
                    "Content-Type: application/x-targz\r\n"
                    "Cache-Control: no-cache\r\n"
                    "Expires: 0\r\n\r\n",
                    download_filename);
                
                // 发送文件内容
                int fd = open("/tmp/bakup.file", O_RDONLY);
                int retry = 3;
                while (fd < 0 && retry-- > 0) {
                    sleep(1);
                    fd = open("/tmp/bakup.file", O_RDONLY);
                }
                
                if (fd >= 0) {
                    char buf[0x400];
                    while (1) {
                        memset(buf, 0, 0x400);
                        int n = read(fd, buf, 0x3FF);
                        if (n <= 0) break;
                        buf[n] = '\0';
                        FCGX_PutStr(buf, n, request.out);
                    }
                    close(fd);
                }
                
                memset(download_filename, 0, 0x100);
                if (request_data->output_fd >= 0) close(request_data->output_fd);
                unlink("/tmp/bakup.file");
                goto cleanup;
            }
            
            // 生成 JSON 响应
            char *json = blobmsg_format_json_with_cb(...);
            request_data->response = json;
            
            // Session Cookie 处理
            if (system_state < 2) {
                char *session = request_data->session_id;
                if (session) {
                    FCGX_FPrintF(request.out,
                        "Status: 200 OK\r\n"
                        "Set-Cookie: COMFAST_SESSIONID=%s; Path=/; Version=1\r\n\r\n",
                        session);
                } else {
                    FCGX_FPrintF(request.out,
                        "Status: 200 OK\r\n"
                        "Set-Cookie: COMFAST_SESSIONID=DELETED; "
                        "Expires=Thu, 01-Jan-1970 00:00:01 GMT; Path=/; Version=1\r\n\r\n");
                }
                free(session);
            }
            goto cleanup;

    send_error:
        response_400(request);  // 或 response_404
        
    cleanup:
        // 释放 blob 缓冲区
        blob_buf_free(&blob_buf1);
        blob_buf_free(&blob_buf2);
        
        // 完成 FCGI 请求
        FCGX_Finish_r(&request);
        
        // 检查是否需要应用配置变更
        if (config_action_get()) {
            apply_settings();
        }
        
    }  // 继续 while(1) 主循环
    
    return 0;
}























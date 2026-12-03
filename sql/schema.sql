-- 五子棋对战 数据库初始化脚本
-- 用法: mysql -h127.0.0.1 -P3306 -u<用户名> -p < schema.sql

CREATE DATABASE IF NOT EXISTS `gobang`
  DEFAULT CHARACTER SET utf8;

USE `gobang`;

-- 用户表
-- 注意：password 使用 MySQL PASSWORD() 的无盐哈希，仅用于教学/演示；
--       MySQL 8.0 已移除该函数，生产环境请改为 bcrypt / Argon2。
CREATE TABLE IF NOT EXISTS `user` (
  `id`          varchar(32)  NOT NULL COMMENT '用户名，同时作为主键',
  `password`    varchar(255) NOT NULL COMMENT '密码（MySQL PASSWORD() 哈希，仅供演示）',
  `total_count` int(11)      DEFAULT 0 COMMENT '总场次',
  `win_count`   int(11)      DEFAULT 0 COMMENT '胜场',
  PRIMARY KEY (`id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8;

-- 早期练习遗留的表（可选，不影响主流程）
-- CREATE TABLE `tmp` (
--   `id`   int(11)     NOT NULL,
--   `name` varchar(32) DEFAULT NULL,
--   PRIMARY KEY (`id`)
-- ) ENGINE=InnoDB DEFAULT CHARSET=utf8;

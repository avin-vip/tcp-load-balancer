#!/bin/bash

echo "Stopping TCP Load Balancer services..."

pkill -SIGTERM -f "load_balancer" 2>/dev/null && echo "  Stopped load balancer"
pkill -SIGTERM -f "backend_server" 2>/dev/null && echo "  Stopped backend servers"

sleep 1
pkill -9 -f "backend_server" 2>/dev/null || true
pkill -9 -f "load_balancer" 2>/dev/null || true

echo "All services stopped"

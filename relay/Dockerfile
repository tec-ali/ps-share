FROM python:3.12-alpine
WORKDIR /app
COPY relay.py .
EXPOSE 9989
CMD ["python3", "-u", "relay.py", "--port", "9989"]

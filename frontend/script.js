document.addEventListener('DOMContentLoaded', function() {
  const loginForm = document.getElementById('loginForm');
  if (loginForm) {
    loginForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/login', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('username').value,
          password: document.getElementById('password').value
        })
      })
      .then(res => res.json())
      .then(data => {
        if(data.status === 'success') {
          localStorage.setItem('username', document.getElementById('username').value);
          window.location.href = 'book_appointment.html';
        } else {
          document.getElementById('loginMsg').textContent = 'Invalid username or password!';
        }
      });
    });
  }

  const signupForm = document.getElementById('signupForm');
  if (signupForm) {
    signupForm.addEventListener('submit', function(e) {
      e.preventDefault();
      fetch('/api/signup', {
        method: 'POST',
        body: JSON.stringify({
          username: document.getElementById('newusername').value,
          password: document.getElementById('newpassword').value,
          emailid: document.getElementById('emailid').value,
          mobilenumber: document.getElementById('mobilenumber').value
        })
      })
      .then(res => res.json())
      .then(data => {
        if(data.status === 'success') {
          window.location.href = 'login.html';
        } else {
          document.getElementById('signupMsg').textContent = 'Signup failed!';
        }
      });
    });
  }
});

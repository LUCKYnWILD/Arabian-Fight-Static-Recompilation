# Asks where arabfgt.zip is, and prints the path (nothing if you cancel)
Add-Type -AssemblyName System.Windows.Forms
$dialog = New-Object System.Windows.Forms.OpenFileDialog
$dialog.Title = 'Where is your Arabian Fight ROM (arabfgt.zip)?'
$dialog.Filter = 'MAME ROM zip (*.zip)|*.zip|All files (*.*)|*.*'
$dialog.InitialDirectory = [Environment]::GetFolderPath('UserProfile')
if ($dialog.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) { $dialog.FileName }
